#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace Network::Web
{
// An export the web network library has, as the bridge looks it up by name (Dotnet/ManagedSymbols.h).
struct NamedSender
{
    const char* name;
    void* address;
};

// The packet senders generated from OpenMU's packet definitions (Adapters/WebPacketSenders.generated.cpp).
const std::vector<NamedSender>& GeneratedPacketSenders();

// Sends a whole packet, as the server is to read it, on the connection with this handle
// (Adapters/WebConnectionManager.cpp).
void SendPacket(int32_t handle, std::span<const uint8_t> packet);
} // namespace Network::Web
