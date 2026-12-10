#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace Network::Protocol
{
// The first byte of every MU packet: C1 and C3 have a one-byte size, C2 and C4 a two-byte one (big endian); C3 and
// C4 are encrypted with SimpleModulus.
inline constexpr uint8_t kC1 = 0xC1;
inline constexpr uint8_t kC2 = 0xC2;
inline constexpr uint8_t kC3 = 0xC3;
inline constexpr uint8_t kC4 = 0xC4;

[[nodiscard]] constexpr bool IsPacketType(uint8_t type)
{
    return type == kC1 || type == kC2 || type == kC3 || type == kC4;
}

[[nodiscard]] constexpr bool HasLongSize(uint8_t type)
{
    return type == kC2 || type == kC4;
}

[[nodiscard]] constexpr bool IsEncryptedType(uint8_t type)
{
    return type == kC3 || type == kC4;
}

// The type byte and the size: 2 bytes, or 3 with a long size.
[[nodiscard]] constexpr std::size_t HeaderSize(uint8_t type)
{
    return HasLongSize(type) ? 3 : 2;
}

// The size the header of `bytes` states, once enough of it has arrived; nothing yet, or for a type byte that starts
// no packet (check IsPacketType first).
[[nodiscard]] inline std::optional<std::size_t> StatedSize(std::span<const uint8_t> bytes)
{
    if (bytes.empty() || bytes.size() < HeaderSize(bytes[0]))
    {
        return std::nullopt;
    }
    if (HasLongSize(bytes[0]))
    {
        return (static_cast<std::size_t>(bytes[1]) << 8) | bytes[2];
    }
    return bytes[1];
}

// Writes `size` into the header of `packet`, whose type byte is set.
inline void WriteSize(std::span<uint8_t> packet, std::size_t size)
{
    if (HasLongSize(packet[0]))
    {
        packet[1] = static_cast<uint8_t>(size >> 8);
        packet[2] = static_cast<uint8_t>(size);
        return;
    }
    packet[1] = static_cast<uint8_t>(size);
}
} // namespace Network::Protocol
