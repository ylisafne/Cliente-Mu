#include "Network/Protocol/Xor32.h"

#include "Network/Protocol/PacketHeader.h"

namespace Network::Protocol
{
void EncryptXor32(std::span<uint8_t> packet)
{
    if (packet.empty() || !IsPacketType(packet[0]))
    {
        return;
    }
    // The code, the first byte after the header, stays as it is.
    for (std::size_t index = HeaderSize(packet[0]) + 1; index < packet.size(); ++index)
    {
        packet[index] ^= packet[index - 1] ^ kXor32Key[index % kXor32Key.size()];
    }
}

void ApplyXor3(std::span<uint8_t> bytes)
{
    for (std::size_t index = 0; index < bytes.size(); ++index)
    {
        bytes[index] ^= kXor3Key[index % kXor3Key.size()];
    }
}
} // namespace Network::Protocol
