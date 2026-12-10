#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace Network::Protocol
{
// OpenMU's Xor32 key for Season 6 and later clients (MUnique.OpenMU.Network's DefaultKeys.Xor32Key).
inline constexpr std::array<uint8_t, 32> kXor32Key{
    0xAB, 0x11, 0xCD, 0xFE, 0x18, 0x23, 0xC5, 0xA3, 0xCA, 0x33, 0xC1, 0xCC, 0x66, 0x67, 0x21, 0xF3,
    0x32, 0x12, 0x15, 0x35, 0x29, 0xFF, 0xFE, 0x1D, 0x44, 0xEF, 0xCD, 0x41, 0x26, 0x3C, 0x4E, 0x4D};

// The Xor3 key that "encrypts" the login name and password inside the login packet.
inline constexpr std::array<uint8_t, 3> kXor3Key{0xFC, 0xCF, 0xAB};

// Encrypts a whole packet the client sends to a game server with Xor32, in place, before SimpleModulus: every byte
// after the packet's code is xored with the byte before it, as already encrypted, and the key byte at its index.
void EncryptXor32(std::span<uint8_t> packet);

// Xors `bytes` with the Xor3 key, the first byte with its first byte.
void ApplyXor3(std::span<uint8_t> bytes);
} // namespace Network::Protocol
