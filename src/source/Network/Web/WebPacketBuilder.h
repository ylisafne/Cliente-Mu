#pragma once

#include "Network/Protocol/PacketHeader.h"
#include "Network/Protocol/Xor32.h"
#include "Network/Web/WebPacketSenders.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Network::Web
{
// The UTF-8 bytes of a null-terminated UTF-16 string, as the desktop library's Encoding.UTF8 writes them; a lone
// surrogate becomes U+FFFD.
inline std::string ToUtf8(const char16_t* text)
{
    std::string out;
    if (text == nullptr)
    {
        return out;
    }
    for (const char16_t* at = text; *at != u'\0'; ++at)
    {
        uint32_t code = *at;
        if (code >= 0xD800 && code <= 0xDBFF && at[1] >= 0xDC00 && at[1] <= 0xDFFF)
        {
            code = 0x10000 + ((code - 0xD800) << 10) + (at[1] - 0xDC00);
            ++at;
        }
        else if (code >= 0xD800 && code <= 0xDFFF)
        {
            code = 0xFFFD;
        }
        if (code < 0x80)
        {
            out += static_cast<char>(code);
        }
        else if (code < 0x800)
        {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        else if (code < 0x10000)
        {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        else
        {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }
    return out;
}

inline std::size_t Utf8Length(const char16_t* text)
{
    return ToUtf8(text).size();
}

// Writes one packet the way OpenMU's packet structures (MUnique.OpenMU.Network.Packets) do: the header, then each
// field at its index. Unwritten bytes are zero.
class PacketBuilder
{
public:
    PacketBuilder(uint8_t type, std::size_t size, uint8_t code) : m_data(size, 0)
    {
        m_data[0] = type;
        Protocol::WriteSize(m_data, size);
        m_data[Protocol::HeaderSize(type)] = code;
    }

    PacketBuilder(uint8_t type, std::size_t size, uint8_t code, uint8_t subCode) : PacketBuilder(type, size, code)
    {
        m_data[Protocol::HeaderSize(type) + 1] = subCode;
    }

    // From `index` to the end of the packet.
    std::size_t Rest(std::size_t index) const
    {
        return m_data.size() > index ? m_data.size() - index : 0;
    }

    void Byte(std::size_t index, uint8_t value)
    {
        m_data.at(index) = value;
    }

    // `length` bits of `value` at bit `leftShifted` of the byte; the byte's other bits stay.
    void Bits(std::size_t index, uint8_t value, int length, int leftShifted)
    {
        const auto mask = static_cast<uint8_t>(((1 << length) - 1) << leftShifted);
        m_data.at(index) = static_cast<uint8_t>((m_data.at(index) & ~mask) | ((value << leftShifted) & mask));
    }

    void Boolean(std::size_t index, bool value, int leftShifted)
    {
        Bits(index, value ? 1 : 0, 1, leftShifted);
    }

    template <typename T> void LittleEndian(std::size_t index, T value)
    {
        for (std::size_t i = 0; i < sizeof(T); ++i)
        {
            m_data.at(index + i) = static_cast<uint8_t>(static_cast<uint64_t>(value) >> (8 * i));
        }
    }

    template <typename T> void BigEndian(std::size_t index, T value)
    {
        for (std::size_t i = 0; i < sizeof(T); ++i)
        {
            m_data.at(index + i) = static_cast<uint8_t>(static_cast<uint64_t>(value) >> (8 * (sizeof(T) - 1 - i)));
        }
    }

    // The UTF-8 bytes of `text` in `length` bytes; a longer text fails the packet, which is then not sent.
    void String(std::size_t index, std::size_t length, const char16_t* text)
    {
        const std::string bytes = ToUtf8(text);
        if (bytes.size() > length)
        {
            m_failed = true;
            return;
        }
        std::copy(bytes.begin(), bytes.end(), m_data.begin() + static_cast<std::ptrdiff_t>(index));
    }

    // `count` bytes in `length`; more than fit fails the packet, which is then not sent.
    void Binary(std::size_t index, std::size_t length, const uint8_t* bytes, std::size_t count)
    {
        if (count > length || (count > 0 && bytes == nullptr))
        {
            m_failed = true;
            return;
        }
        std::copy(bytes, bytes + count, m_data.begin() + static_cast<std::ptrdiff_t>(index));
    }

    // Xors every byte from `index` on with the Xor3 key, the byte at `index` with its first byte.
    void XorFrom(std::size_t index)
    {
        if (index < m_data.size())
        {
            Protocol::ApplyXor3(std::span(m_data).subspan(index));
        }
    }

    void SendTo(int32_t handle) const
    {
        if (!m_failed)
        {
            SendPacket(handle, m_data);
        }
    }

private:
    std::vector<uint8_t> m_data;
    bool m_failed = false;
};
} // namespace Network::Web
