#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Network::Protocol
{
// The keys of one direction of SimpleModulus, MU's block cipher for C3 and C4 packets.
struct SimpleModulusKeys
{
    std::array<uint32_t, 4> modulus;
    std::array<uint32_t, 4> xorKey;
    // The encryption key for an encryptor, the decryption key for a decryptor.
    std::array<uint32_t, 4> cryptKey;
};

// OpenMU's default keys of the client (MUnique.OpenMU.Network's PipelinedSimpleModulusEncryptor.DefaultClientKey and
// PipelinedSimpleModulusDecryptor.DefaultClientKey), the same as the original client's Enc1.dat and Dec2.dat.
inline constexpr SimpleModulusKeys kClientEncryptionKeys{
    {128079, 164742, 70235, 106898}, {48413, 46165, 15171, 37433}, {23489, 11911, 19816, 13647}};
inline constexpr SimpleModulusKeys kClientDecryptionKeys{
    {73326, 109989, 98843, 171058}, {62004, 64409, 35374, 64599}, {18035, 30340, 24701, 11141}};

// Encrypts the C3 and C4 packets the client sends. Each gets a counter byte in front of its code, which the server
// checks, so one encryptor serves one connection and sees every C3 and C4 packet it sends, in order.
class SimpleModulusEncryptor
{
public:
    explicit SimpleModulusEncryptor(const SimpleModulusKeys& keys);

    // The packet as it goes on the wire: C1 and C2 packets as they are, C3 and C4 packets encrypted.
    [[nodiscard]] std::vector<uint8_t> Encrypt(std::span<const uint8_t> packet);

private:
    SimpleModulusKeys m_keys;
    uint8_t m_counter = 0;
};

// Decrypts the C3 and C4 packets the server sends.
class SimpleModulusDecryptor
{
public:
    explicit SimpleModulusDecryptor(const SimpleModulusKeys& keys);

    // The packet as the server wrote it: C1 and C2 packets as they are, C3 and C4 packets decrypted, with their header
    // type kept and their size the decrypted one. Nothing when a block of it does not decrypt.
    [[nodiscard]] std::optional<std::vector<uint8_t>> Decrypt(std::span<const uint8_t> packet) const;

private:
    SimpleModulusKeys m_keys;
};
} // namespace Network::Protocol
