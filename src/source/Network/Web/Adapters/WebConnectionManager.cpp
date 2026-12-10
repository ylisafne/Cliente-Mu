// The web target's network library: the ConnectionManager_* exports of the desktop one (ClientLibrary), over a
// WebSocket relay that carries each connection's TCP byte stream as binary messages (the protocol DeferredTcpPipe.cs
// speaks on desktop). A browser opens no TCP socket, so every connection goes through a relay: the one in
// config.ini, or else the page's own at /relay/{host}/{port}.
//
// Everything runs on the browser's main thread, the game's: the exports are called from the game loop and the
// WebSocket callbacks arrive between its frames.
#include "Network/Web/WebConnectionManager.h"

#include "Network/Protocol/PacketHeader.h"
#include "Network/Protocol/SimpleModulus.h"
#include "Network/Protocol/Xor32.h"
#include "Network/Web/WebPacketBuilder.h"
#include "Network/Web/WebPacketSenders.h"

#include <SDL3/SDL_log.h>
#include <emscripten/emscripten.h>
#include <emscripten/websocket.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Network::Web
{
namespace
{
using PacketCallback = void (*)(int32_t handle, int32_t size, uint8_t* data);
using HandleCallback = void (*)(int32_t handle);
using LogCallback = void (*)(uint8_t level, const char* message);

// The desktop library's ManagedLog levels.
enum class LogLevel : uint8_t
{
    Debug,
    Info,
    Warning,
    Error,
};

LogCallback g_log = nullptr;
std::string g_relay;
int32_t g_lastHandle = 0;

// clang-format off
// ?nettrace in the page's address: every packet sent and received goes to the browser's console.
EM_JS(int, mu_page_net_trace, (), {
    return (typeof location !== 'undefined' && new URLSearchParams(location.search).has('nettrace')) ? 1 : 0;
});
// clang-format on

void Log(LogLevel level, const std::string& message)
{
    // Also in the browser's console, where a page's problems are looked for.
    SDL_Log("%s", message.c_str());
    if (g_log != nullptr)
    {
        g_log(static_cast<uint8_t>(level), message.c_str());
    }
}

void TracePacket(const char* direction, int32_t handle, std::span<const uint8_t> packet)
{
    static const bool trace = mu_page_net_trace() != 0;
    if (!trace)
    {
        return;
    }
    std::string text;
    const std::size_t shown = std::min<std::size_t>(packet.size(), 24);
    for (std::size_t i = 0; i < shown; ++i)
    {
        char hex[4];
        std::snprintf(hex, sizeof(hex), "%02X ", packet[i]);
        text += hex;
    }
    SDL_Log("NET %s handle=%d bytes=%zu: %s%s", direction, handle, packet.size(), text.c_str(),
            packet.size() > shown ? "..." : "");
}

// clang-format off
// The page's relay: Module.muRelay when the page sets one, else /relay/ on the page's own host.
EM_JS(char*, mu_page_relay, (), {
    var relay = (typeof Module !== 'undefined' && Module.muRelay) ? Module.muRelay
        : (location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/relay/{host}/{port}';
    return stringToNewUTF8(relay);
});
// clang-format on

std::string RelayTemplate()
{
    if (!g_relay.empty())
    {
        return g_relay;
    }
    char* relay = mu_page_relay();
    std::string result = relay != nullptr ? relay : "";
    std::free(relay);
    return result;
}

std::string EscapeUriComponent(const std::string& value)
{
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char c : value)
    {
        if (std::isalnum(c) != 0 || c == '-' || c == '_' || c == '.' || c == '~')
        {
            out += static_cast<char>(c);
            continue;
        }
        out += '%';
        out += kHex[c >> 4];
        out += kHex[c & 0xF];
    }
    return out;
}

std::string ReplaceAll(std::string text, const std::string& from, const std::string& to)
{
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
    {
        text.replace(at, from.size(), to);
    }
    return text;
}

void* AsUserData(int32_t handle)
{
    return reinterpret_cast<void*>(static_cast<intptr_t>(handle));
}

int32_t FromUserData(void* userData)
{
    return static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
}

class WebConnection;
std::map<int32_t, std::unique_ptr<WebConnection>>& Connections()
{
    static std::map<int32_t, std::unique_ptr<WebConnection>> connections;
    return connections;
}

WebConnection* Find(int32_t handle)
{
    const auto found = Connections().find(handle);
    return found != Connections().end() ? found->second.get() : nullptr;
}

class WebConnection
{
public:
    WebConnection(int32_t handle, bool encrypted, PacketCallback onPacket, HandleCallback onDisconnected,
                  HandleCallback onOpened)
        : m_handle(handle), m_onPacket(onPacket), m_onDisconnected(onDisconnected), m_onOpened(onOpened)
    {
        if (encrypted)
        {
            m_encryptor.emplace(Protocol::kClientEncryptionKeys);
            m_decryptor.emplace(Protocol::kClientDecryptionKeys);
        }
    }

    WebConnection(const WebConnection&) = delete;
    WebConnection& operator=(const WebConnection&) = delete;

    ~WebConnection()
    {
        if (m_socket > 0)
        {
            emscripten_websocket_close(m_socket, 1000, "");
            emscripten_websocket_delete(m_socket);
        }
    }

    bool Open(const std::string& url)
    {
        EmscriptenWebSocketCreateAttributes attributes;
        emscripten_websocket_init_create_attributes(&attributes);
        attributes.url = url.c_str();
        attributes.protocols = nullptr;
        attributes.createOnMainThread = EM_TRUE;
        m_socket = emscripten_websocket_new(&attributes);
        if (m_socket <= 0)
        {
            return false;
        }
        void* userData = AsUserData(m_handle);
        emscripten_websocket_set_onopen_callback(m_socket, userData, &OnOpen);
        emscripten_websocket_set_onmessage_callback(m_socket, userData, &OnMessage);
        emscripten_websocket_set_onerror_callback(m_socket, userData, &OnError);
        emscripten_websocket_set_onclose_callback(m_socket, userData, &OnClose);
        return true;
    }

    // A whole packet with its size written; encrypted here when the connection is. Kept until the relay is open.
    void Send(std::span<const uint8_t> packet)
    {
        TracePacket("send", m_handle, packet);
        std::vector<uint8_t> bytes(packet.begin(), packet.end());
        if (m_encryptor)
        {
            Protocol::EncryptXor32(bytes);
            bytes = m_encryptor->Encrypt(bytes);
        }
        if (!m_open)
        {
            m_pending.insert(m_pending.end(), bytes.begin(), bytes.end());
            return;
        }
        Write(bytes);
    }

    void BeginReceive()
    {
        m_receiving = true;
        Deliver();
    }

    // Ends the connection; the game hears of it unless it asked for it. Destroys this object.
    static void End(int32_t handle, bool tellGame)
    {
        const auto found = Connections().find(handle);
        if (found == Connections().end())
        {
            return;
        }
        std::unique_ptr<WebConnection> connection = std::move(found->second);
        Connections().erase(found);
        if (tellGame)
        {
            connection->m_onDisconnected(handle);
        }
    }

private:
    static EM_BOOL OnOpen(int, const EmscriptenWebSocketOpenEvent*, void* userData)
    {
        WebConnection* connection = Find(FromUserData(userData));
        if (connection == nullptr)
        {
            return EM_TRUE;
        }
        connection->m_open = true;
        Log(LogLevel::Info, "NET: relay open, handle=" + std::to_string(connection->m_handle));
        if (!connection->m_pending.empty())
        {
            std::vector<uint8_t> pending;
            pending.swap(connection->m_pending);
            if (!connection->Write(pending))
            {
                return EM_TRUE;
            }
        }
        connection->m_onOpened(connection->m_handle);
        return EM_TRUE;
    }

    static EM_BOOL OnMessage(int, const EmscriptenWebSocketMessageEvent* event, void* userData)
    {
        WebConnection* connection = Find(FromUserData(userData));
        if (connection == nullptr || event->isText)
        {
            return EM_TRUE;
        }
        connection->m_received.insert(connection->m_received.end(), event->data, event->data + event->numBytes);
        connection->Deliver();
        return EM_TRUE;
    }

    static EM_BOOL OnError(int, const EmscriptenWebSocketErrorEvent*, void* userData)
    {
        Log(LogLevel::Error, "NET: relay error, handle=" + std::to_string(FromUserData(userData)));
        return EM_TRUE;
    }

    static EM_BOOL OnClose(int, const EmscriptenWebSocketCloseEvent* event, void* userData)
    {
        const int32_t handle = FromUserData(userData);
        WebConnection* connection = Find(handle);
        if (connection == nullptr)
        {
            return EM_TRUE;
        }
        Log(connection->m_open ? LogLevel::Info : LogLevel::Error,
            std::string("NET: ") + (connection->m_open ? "relay closed" : "relay connection failed") + ", handle=" +
                std::to_string(handle) + ", code=" + std::to_string(event->code) +
                (event->reason[0] != '\0' ? std::string(", reason=") + event->reason : std::string()));
        End(handle, true);
        return EM_TRUE;
    }

    // False when the send failed, which ended the connection and destroyed this object.
    bool Write(const std::vector<uint8_t>& bytes)
    {
        if (emscripten_websocket_send_binary(m_socket, const_cast<uint8_t*>(bytes.data()),
                                             static_cast<uint32_t>(bytes.size())) == EMSCRIPTEN_RESULT_SUCCESS)
        {
            return true;
        }
        Log(LogLevel::Error, "NET: send failed, handle=" + std::to_string(m_handle));
        End(m_handle, true);
        return false;
    }

    // Hands the game every whole packet received so far, once it asked to receive.
    void Deliver()
    {
        if (!m_receiving)
        {
            return;
        }
        const int32_t handle = m_handle;
        std::size_t offset = 0;
        while (offset < m_received.size())
        {
            const std::span<const uint8_t> rest(m_received.data() + offset, m_received.size() - offset);
            if (!Protocol::IsPacketType(rest[0]))
            {
                Log(LogLevel::Error, "NET: received bytes that start no packet, handle=" + std::to_string(handle));
                End(handle, true);
                return;
            }
            const std::optional<std::size_t> size = Protocol::StatedSize(rest);
            if (!size || rest.size() < *size)
            {
                break;
            }
            if (*size <= Protocol::HeaderSize(rest[0]))
            {
                Log(LogLevel::Error, "NET: received a packet too short, handle=" + std::to_string(handle));
                End(handle, true);
                return;
            }
            const std::span<const uint8_t> packet = rest.first(*size);
            offset += *size;
            std::optional<std::vector<uint8_t>> plain =
                m_decryptor ? m_decryptor->Decrypt(packet) : std::vector<uint8_t>(packet.begin(), packet.end());
            if (!plain)
            {
                Log(LogLevel::Error, "NET: received a packet that does not decrypt, handle=" + std::to_string(handle));
                End(handle, true);
                return;
            }
            TracePacket("recv", handle, *plain);
            m_onPacket(handle, static_cast<int32_t>(plain->size()), plain->data());
            if (Find(handle) != this)
            {
                return; // the game ended the connection while handling the packet
            }
        }
        m_received.erase(m_received.begin(), m_received.begin() + static_cast<std::ptrdiff_t>(offset));
    }

    int32_t m_handle;
    PacketCallback m_onPacket;
    HandleCallback m_onDisconnected;
    HandleCallback m_onOpened;
    std::optional<Protocol::SimpleModulusEncryptor> m_encryptor;
    std::optional<Protocol::SimpleModulusDecryptor> m_decryptor;
    EMSCRIPTEN_WEBSOCKET_T m_socket = 0;
    bool m_open = false;
    bool m_receiving = false;
    std::vector<uint8_t> m_pending;
    std::vector<uint8_t> m_received;
};

// --- The exports -------------------------------------------------------------------------------------------------

void SetLogCallback(LogCallback callback)
{
    g_log = callback;
}

const char* GetLibraryVersion()
{
    return "web (WebSocket relay)";
}

void SetRelay(const char16_t* relay)
{
    g_relay = ToUtf8(relay);
    while (!g_relay.empty() && std::isspace(static_cast<unsigned char>(g_relay.back())) != 0)
    {
        g_relay.pop_back();
    }
    while (!g_relay.empty() && std::isspace(static_cast<unsigned char>(g_relay.front())) != 0)
    {
        g_relay.erase(g_relay.begin());
    }
}

int32_t BeginConnect(const char16_t* host, int32_t port, uint8_t isEncrypted, PacketCallback onPacketReceived,
                     HandleCallback onDisconnected, HandleCallback onOpened)
{
    if (host == nullptr || onPacketReceived == nullptr || onDisconnected == nullptr || onOpened == nullptr)
    {
        Log(LogLevel::Error, "NET: Connection failed: missing host or callback");
        return -1;
    }
    const std::string relay = RelayTemplate();
    const std::string url = ReplaceAll(ReplaceAll(relay, "{host}", EscapeUriComponent(ToUtf8(host))), "{port}",
                                       std::to_string(port));
    const int32_t handle = ++g_lastHandle;
    auto connection =
        std::make_unique<WebConnection>(handle, isEncrypted == 1, onPacketReceived, onDisconnected, onOpened);
    WebConnection* opened = connection.get();
    Connections().emplace(handle, std::move(connection));
    if (!opened->Open(url))
    {
        Connections().erase(handle);
        Log(LogLevel::Error, "NET: Connection failed: could not open the relay at " + url);
        return -1;
    }
    Log(LogLevel::Info, "NET: connecting through the relay at " + url + ", handle=" + std::to_string(handle));
    return handle;
}

void Send(int32_t handle, const uint8_t* data, int32_t count)
{
    WebConnection* connection = Find(handle);
    if (connection == nullptr || data == nullptr || count <= 0)
    {
        Log(LogLevel::Error, "NET: Send skipped; connection handle=" + std::to_string(handle) + " not found");
        return;
    }
    std::vector<uint8_t> packet(data, data + count);
    if (!Protocol::IsPacketType(packet[0]) || packet.size() < Protocol::HeaderSize(packet[0]))
    {
        Log(LogLevel::Error, "NET: Send skipped; not a packet, handle=" + std::to_string(handle));
        return;
    }
    Protocol::WriteSize(packet, packet.size()); // as the desktop library's SetPacketSize
    connection->Send(packet);
}

void BeginReceive(int32_t handle)
{
    if (WebConnection* connection = Find(handle))
    {
        connection->BeginReceive();
    }
}

void Disconnect(int32_t handle)
{
    WebConnection::End(handle, false);
}

// The hand-written senders of ClientLibrary (ConnectionManager.*.Custom.cs).

void SendLogin(int32_t handle, const char16_t* username, const char16_t* password, uint32_t tickCount,
               const uint8_t* clientVersion, const uint8_t* clientSerial)
{
    constexpr std::size_t kUsernameLength = 10;
    constexpr std::size_t kPasswordLength = 20;
    constexpr std::size_t kVersionLength = 5;
    constexpr std::size_t kSerialLength = 16;
    if (username == nullptr || password == nullptr || clientVersion == nullptr || clientSerial == nullptr)
    {
        Log(LogLevel::Error, "NET: Login packet staging failed: missing argument");
        return;
    }
    std::string user = ToUtf8(username);
    std::string pass = ToUtf8(password);
    if (user.size() > kUsernameLength || pass.size() > kPasswordLength)
    {
        Log(LogLevel::Error, "NET: Login packet staging failed: credentials exceed the packet's fields");
        return;
    }
    user.resize(kUsernameLength, '\0');
    pass.resize(kPasswordLength, '\0');
    Protocol::ApplyXor3(std::span(reinterpret_cast<uint8_t*>(user.data()), user.size()));
    Protocol::ApplyXor3(std::span(reinterpret_cast<uint8_t*>(pass.data()), pass.size()));

    // LoginLongPassword: C3 F1 01, 60 bytes.
    PacketBuilder packet(Protocol::kC3, 60, 0xF1, 0x01);
    packet.Binary(4, kUsernameLength, reinterpret_cast<const uint8_t*>(user.data()), user.size());
    packet.Binary(14, kPasswordLength, reinterpret_cast<const uint8_t*>(pass.data()), pass.size());
    packet.BigEndian(34, tickCount);
    packet.Binary(38, kVersionLength, clientVersion, kVersionLength);
    packet.Binary(43, kSerialLength, clientSerial, kSerialLength);
    packet.SendTo(handle);
    Log(LogLevel::Info, "NET: Login packet staged, handle=" + std::to_string(handle) + ", bytes=60");
}

void SendRoundTripRequest(int32_t handle, uint32_t token)
{
    PacketBuilder packet(Protocol::kC1, 8, 0xF5, 0x0C);
    packet.LittleEndian(4, token);
    packet.SendTo(handle);
}

// The chat server's Authenticate (C1 00 00, 16 bytes) with the token as text, "encrypted" with Xor3 from byte 6.
void SendAuthenticateExt(int32_t handle, uint16_t roomId, uint32_t token)
{
    constexpr std::size_t kLength = 16;
    constexpr std::size_t kTokenOffset = 6;
    PacketBuilder packet(Protocol::kC1, kLength, 0x00, 0x00);
    packet.LittleEndian(4, roomId);
    const std::string text = std::to_string(token);
    packet.Binary(kTokenOffset, kLength - kTokenOffset, reinterpret_cast<const uint8_t*>(text.data()), text.size());
    packet.XorFrom(kTokenOffset);
    packet.SendTo(handle);
}

// The chat server's ChatMessage (C1 04) with the message "encrypted" with Xor3 from byte 5.
void SendChatMessageExt(int32_t handle, uint8_t senderIndex, const char16_t* message)
{
    constexpr std::size_t kMessageOffset = 5;
    const std::string text = ToUtf8(message);
    PacketBuilder packet(Protocol::kC1, kMessageOffset + text.size(), 0x04);
    packet.Byte(3, senderIndex);
    packet.Byte(4, static_cast<uint8_t>(text.size()));
    packet.Binary(kMessageOffset, text.size(), reinterpret_cast<const uint8_t*>(text.data()), text.size());
    packet.XorFrom(kMessageOffset);
    packet.SendTo(handle);
}

std::vector<NamedSender> ConnectionExports()
{
    return {
        {"ConnectionManager_SetLogCallback", reinterpret_cast<void*>(&SetLogCallback)},
        {"ConnectionManager_GetLibraryVersion", reinterpret_cast<void*>(&GetLibraryVersion)},
        {"ConnectionManager_SetRelay", reinterpret_cast<void*>(&SetRelay)},
        {"ConnectionManager_BeginConnect", reinterpret_cast<void*>(&BeginConnect)},
        {"ConnectionManager_Send", reinterpret_cast<void*>(&Send)},
        {"ConnectionManager_BeginReceive", reinterpret_cast<void*>(&BeginReceive)},
        {"ConnectionManager_Disconnect", reinterpret_cast<void*>(&Disconnect)},
        {"ConnectionManager_SendLogin", reinterpret_cast<void*>(&SendLogin)},
        {"ConnectionManager_SendRoundTripRequest", reinterpret_cast<void*>(&SendRoundTripRequest)},
        {"ConnectionManager_SendAuthenticateExt", reinterpret_cast<void*>(&SendAuthenticateExt)},
        {"ConnectionManager_SendChatMessageExt", reinterpret_cast<void*>(&SendChatMessageExt)},
    };
}
} // namespace

void SendPacket(int32_t handle, std::span<const uint8_t> packet)
{
    if (WebConnection* connection = Find(handle))
    {
        connection->Send(packet);
    }
}

void* FindExport(const char* name)
{
    static const std::map<std::string, void*> exports = [] {
        std::map<std::string, void*> all;
        for (const NamedSender& entry : ConnectionExports())
        {
            all.emplace(entry.name, entry.address);
        }
        for (const NamedSender& entry : GeneratedPacketSenders())
        {
            all.emplace(entry.name, entry.address);
        }
        return all;
    }();
    const auto found = exports.find(name);
    return found != exports.end() ? found->second : nullptr;
}
} // namespace Network::Web
