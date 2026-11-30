#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "a3d/core/result.hpp"

// Shared little-endian binary codec and file envelope used by versioned engine formats.
// The envelope is: 8-byte magic, u32 version, u64 payload size, u32 FNV-1a checksum, payload.
// FNV-1a detects accidental corruption only; it is not authentication.
namespace a3d::io {

constexpr std::uint32_t kMaximumStringBytes = 4096U;
constexpr std::size_t kEnvelopeHeaderSize = 8 + 4 + 8 + 4;
using Magic = std::array<char, 8>;

class ByteWriter {
public:
    void u8(std::uint8_t value) { bytes.push_back(value); }
    void u32(std::uint32_t value) {
        for (unsigned int shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
    void u64(std::uint64_t value) {
        for (unsigned int shift = 0; shift < 64; shift += 8)
            bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFULL));
    }
    void f32(float value) {
        static_assert(sizeof(std::uint32_t) == sizeof(float), "float must be 32-bit");
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }
    // Returns false and writes nothing when the string exceeds kMaximumStringBytes.
    bool string(const std::string& value) {
        if (value.size() > kMaximumStringBytes) return false;
        u32(static_cast<std::uint32_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
        return true;
    }
    std::vector<std::uint8_t> bytes;
};

class ByteReader {
public:
    explicit ByteReader(const std::vector<std::uint8_t>& source) : bytes_(source) {}
    bool u8(std::uint8_t& value) {
        if (offset_ >= bytes_.size()) return false;
        value = bytes_[offset_++];
        return true;
    }
    bool u32(std::uint32_t& value) {
        if (bytes_.size() - offset_ < 4) return false;
        value = 0;
        for (unsigned int shift = 0; shift < 32; shift += 8)
            value |= static_cast<std::uint32_t>(bytes_[offset_++]) << shift;
        return true;
    }
    bool u64(std::uint64_t& value) {
        if (bytes_.size() - offset_ < 8) return false;
        value = 0;
        for (unsigned int shift = 0; shift < 64; shift += 8)
            value |= static_cast<std::uint64_t>(bytes_[offset_++]) << shift;
        return true;
    }
    bool f32(float& value) {
        std::uint32_t bits = 0;
        if (!u32(bits)) return false;
        std::memcpy(&value, &bits, sizeof(value));
        return true;
    }
    bool string(std::string& value) {
        std::uint32_t length = 0;
        if (!u32(length) || length > kMaximumStringBytes || bytes_.size() - offset_ < length) return false;
        value.assign(reinterpret_cast<const char*>(bytes_.data() + offset_), length);
        offset_ += length;
        return true;
    }
    std::size_t remaining() const noexcept { return bytes_.size() - offset_; }
    bool finished() const noexcept { return offset_ == bytes_.size(); }
private:
    const std::vector<std::uint8_t>& bytes_;
    std::size_t offset_{0};
};

std::uint32_t fnv1a(const std::vector<std::uint8_t>& bytes) noexcept;
Result<std::vector<std::uint8_t>> wrap_envelope(const Magic& magic, std::uint32_t version,
                                                const std::vector<std::uint8_t>& payload,
                                                std::uint64_t maximum_payload_bytes);
// Validates magic, version, size and checksum, then returns the payload bytes.
Result<std::vector<std::uint8_t>> unwrap_envelope(const std::vector<std::uint8_t>& file_bytes,
                                                  const Magic& magic, std::uint32_t version);
// Writes to a sibling temporary file and renames it over the destination.
Result<void> write_file_atomic(const std::string& path, const std::vector<std::uint8_t>& bytes);
Result<std::vector<std::uint8_t>> read_file_limited(const std::string& path, std::uint64_t maximum_bytes);

} // namespace a3d::io
