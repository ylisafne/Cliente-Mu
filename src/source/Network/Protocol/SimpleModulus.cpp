#include "Network/Protocol/SimpleModulus.h"

#include "Network/Protocol/PacketHeader.h"

#include <algorithm>
#include <cstring>

namespace Network::Protocol
{
namespace
{
constexpr std::size_t kPlainBlockSize = 8;
constexpr std::size_t kEncryptedBlockSize = 11;
constexpr std::size_t kRingCount = 4;
constexpr uint32_t kLowWord = 0xFFFF;
// Each ring value is written as 16 bits and then the 2 bits at bit 22 of its little-endian bytes.
constexpr int kRingLowBits = 16;
constexpr int kRingHighBitsOffset = 22;
constexpr int kRingHighBits = 2;
// The block's last 16 bits: its size and checksum, scrambled.
constexpr uint8_t kChecksumStart = 0xF8;
constexpr uint8_t kSizeScramble = 0x3D;
constexpr int kBitsPerByte = 8;

using RingBytes = std::array<uint8_t, sizeof(uint32_t)>;

RingBytes ToBytes(uint32_t value)
{
    return {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value >> 16),
            static_cast<uint8_t>(value >> 24)};
}

uint32_t FromBytes(const RingBytes& bytes)
{
    return bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

int ByteOfBit(int bit)
{
    return bit / kBitsPerByte;
}

// Shifts the bits of `buffer` (first byte's highest bit first) right by `shift`, or left by -shift.
void ShiftBits(std::span<uint8_t> buffer, int shift)
{
    if (shift == 0 || buffer.empty())
    {
        return;
    }
    const std::size_t last = buffer.size() - 1;
    if (shift > 0)
    {
        for (std::size_t index = last; index > 0; --index)
        {
            buffer[index] = static_cast<uint8_t>((buffer[index - 1] << (kBitsPerByte - shift)) | (buffer[index] >> shift));
        }
        buffer[0] = static_cast<uint8_t>(buffer[0] >> shift);
        return;
    }
    shift = -shift;
    for (std::size_t index = 0; index < last; ++index)
    {
        buffer[index] = static_cast<uint8_t>((buffer[index + 1] >> (kBitsPerByte - shift)) | (buffer[index] << shift));
    }
    buffer[last] = static_cast<uint8_t>(buffer[last] << shift);
}

// Ors `length` bits of `source`, from bit `sourceBit`, into `destination` at bit `destinationBit`; the next bit.
int AddBits(uint8_t* destination, int destinationBit, const uint8_t* source, int sourceBit, int length)
{
    const int sourceEndBit = sourceBit + length;
    const int bufferSize = ByteOfBit(sourceEndBit - 1) + 1 - ByteOfBit(sourceBit);
    std::vector<uint8_t> buffer(static_cast<std::size_t>(bufferSize) + 1, 0);
    std::memcpy(buffer.data(), source + ByteOfBit(sourceBit), static_cast<std::size_t>(bufferSize));
    if (sourceEndBit % kBitsPerByte != 0)
    {
        buffer[bufferSize - 1] &= static_cast<uint8_t>(0xFF << (kBitsPerByte - sourceEndBit % kBitsPerByte));
    }
    const int shiftLeft = sourceBit % kBitsPerByte;
    const int shiftRight = destinationBit % kBitsPerByte;
    ShiftBits(std::span(buffer).first(static_cast<std::size_t>(bufferSize)), -shiftLeft);
    ShiftBits(buffer, shiftRight);
    const int written = bufferSize + (shiftRight > shiftLeft ? 1 : 0);
    uint8_t* target = destination + ByteOfBit(destinationBit);
    for (int index = 0; index < written; ++index)
    {
        target[index] |= buffer[index];
    }
    return destinationBit + length;
}

// Encrypts `size` (1 to 8) plain bytes into 11.
void EncryptBlock(const SimpleModulusKeys& keys, std::span<const uint8_t> plain, uint8_t* encrypted)
{
    std::array<uint8_t, kPlainBlockSize> source{};
    std::copy(plain.begin(), plain.end(), source.begin());

    std::array<uint32_t, kRingCount> ring{};
    uint32_t previous = 0;
    for (std::size_t index = 0; index < kRingCount; ++index)
    {
        const uint32_t word = source[index * 2] | (source[index * 2 + 1] << 8);
        const uint64_t mixed = keys.xorKey[index] ^ word ^ previous;
        ring[index] = static_cast<uint32_t>((mixed * keys.cryptKey[index]) % keys.modulus[index]);
        previous = ring[index] & kLowWord;
    }
    for (std::size_t index = 0; index + 1 < kRingCount; ++index)
    {
        ring[index] ^= keys.xorKey[index] ^ (ring[index + 1] & kLowWord);
    }

    std::memset(encrypted, 0, kEncryptedBlockSize);
    int bit = 0;
    for (const uint32_t value : ring)
    {
        const RingBytes bytes = ToBytes(value);
        bit = AddBits(encrypted, bit, bytes.data(), 0, kRingLowBits);
        bit = AddBits(encrypted, bit, bytes.data(), kRingHighBitsOffset, kRingHighBits);
    }
    uint8_t checksum = kChecksumStart;
    for (const uint8_t value : source)
    {
        checksum ^= value;
    }
    const std::array<uint8_t, 2> tail{static_cast<uint8_t>(checksum ^ plain.size() ^ kSizeScramble), checksum};
    AddBits(encrypted, bit, tail.data(), 0, kRingLowBits);
}

// Decrypts 11 bytes into 8; how many of them are the packet's, or nothing when the checksum is wrong.
std::optional<std::size_t> DecryptBlock(const SimpleModulusKeys& keys, const uint8_t* encrypted, uint8_t* plain)
{
    std::array<uint32_t, kRingCount> ring{};
    int bit = 0;
    for (uint32_t& value : ring)
    {
        RingBytes bytes{};
        AddBits(bytes.data(), 0, encrypted, bit, kRingLowBits);
        bit += kRingLowBits;
        AddBits(bytes.data(), kRingHighBitsOffset, encrypted, bit, kRingHighBits);
        bit += kRingHighBits;
        value = FromBytes(bytes);
    }
    for (std::size_t index = kRingCount - 1; index-- > 0;)
    {
        ring[index] ^= keys.xorKey[index] ^ (ring[index + 1] & kLowWord);
    }

    uint32_t previous = 0;
    for (std::size_t index = 0; index < kRingCount; ++index)
    {
        const uint64_t product = static_cast<uint64_t>(keys.cryptKey[index]) * ring[index];
        const uint32_t word = static_cast<uint32_t>(product % keys.modulus[index]) ^ keys.xorKey[index] ^ previous;
        previous = ring[index] & kLowWord;
        plain[index * 2] = static_cast<uint8_t>(word);
        plain[index * 2 + 1] = static_cast<uint8_t>(word >> 8);
    }

    std::array<uint8_t, sizeof(uint32_t)> tail{};
    AddBits(tail.data(), 0, encrypted, bit, kRingLowBits);
    uint8_t checksum = kChecksumStart;
    for (std::size_t index = 0; index < kPlainBlockSize; ++index)
    {
        checksum ^= plain[index];
    }
    if (checksum != tail[1])
    {
        return std::nullopt;
    }
    const std::size_t size = tail[0] ^ tail[1] ^ kSizeScramble;
    if (size == 0 || size > kPlainBlockSize)
    {
        return std::nullopt;
    }
    return size;
}
} // namespace

SimpleModulusEncryptor::SimpleModulusEncryptor(const SimpleModulusKeys& keys) : m_keys(keys) {}

std::vector<uint8_t> SimpleModulusEncryptor::Encrypt(std::span<const uint8_t> packet)
{
    if (packet.empty() || !IsEncryptedType(packet[0]))
    {
        return {packet.begin(), packet.end()};
    }
    const std::size_t headerSize = HeaderSize(packet[0]);
    // The counter takes the place of the size's last byte; everything from it on is encrypted.
    std::vector<uint8_t> content(packet.begin() + static_cast<std::ptrdiff_t>(headerSize - 1), packet.end());
    content[0] = m_counter++;

    const std::size_t blocks = (content.size() + kPlainBlockSize - 1) / kPlainBlockSize;
    std::vector<uint8_t> encrypted(headerSize + blocks * kEncryptedBlockSize, 0);
    encrypted[0] = packet[0];
    WriteSize(encrypted, encrypted.size());
    for (std::size_t block = 0; block < blocks; ++block)
    {
        const std::size_t start = block * kPlainBlockSize;
        const std::size_t length = std::min(kPlainBlockSize, content.size() - start);
        EncryptBlock(m_keys, std::span(content).subspan(start, length),
                     encrypted.data() + headerSize + block * kEncryptedBlockSize);
    }
    return encrypted;
}

SimpleModulusDecryptor::SimpleModulusDecryptor(const SimpleModulusKeys& keys) : m_keys(keys) {}

std::optional<std::vector<uint8_t>> SimpleModulusDecryptor::Decrypt(std::span<const uint8_t> packet) const
{
    if (packet.empty() || !IsEncryptedType(packet[0]))
    {
        return std::vector<uint8_t>(packet.begin(), packet.end());
    }
    const std::size_t headerSize = HeaderSize(packet[0]);
    if (packet.size() < headerSize || (packet.size() - headerSize) % kEncryptedBlockSize != 0)
    {
        return std::nullopt;
    }

    // The first decrypted byte stands where the size's last byte goes (the sender's counter), as in Encrypt.
    std::vector<uint8_t> decrypted(headerSize - 1, 0);
    decrypted[0] = packet[0];
    std::array<uint8_t, kPlainBlockSize> plain{};
    for (std::size_t offset = headerSize; offset < packet.size(); offset += kEncryptedBlockSize)
    {
        const std::optional<std::size_t> size = DecryptBlock(m_keys, packet.data() + offset, plain.data());
        if (!size)
        {
            return std::nullopt;
        }
        decrypted.insert(decrypted.end(), plain.begin(), plain.begin() + static_cast<std::ptrdiff_t>(*size));
    }
    if (decrypted.size() < headerSize)
    {
        return std::nullopt;
    }
    WriteSize(decrypted, decrypted.size());
    return decrypted;
}
} // namespace Network::Protocol
