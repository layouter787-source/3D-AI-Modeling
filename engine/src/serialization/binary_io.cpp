#include "a3d/serialization/binary_io.hpp"

#include <filesystem>
#include <fstream>
#include <system_error>

namespace a3d::io {

std::uint32_t fnv1a(const std::vector<std::uint8_t>& bytes) noexcept {
    std::uint32_t value = 2166136261U;
    for (const std::uint8_t byte : bytes) {
        value ^= byte;
        value *= 16777619U;
    }
    return value;
}

Result<std::vector<std::uint8_t>> wrap_envelope(const Magic& magic, std::uint32_t version,
                                                const std::vector<std::uint8_t>& payload,
                                                std::uint64_t maximum_payload_bytes) {
    using R = Result<std::vector<std::uint8_t>>;
    if (payload.size() > maximum_payload_bytes)
        return R::failure(ErrorCode::CapacityExceeded, "Serialized payload exceeds the supported size");
    ByteWriter header;
    header.bytes.reserve(kEnvelopeHeaderSize + payload.size());
    for (const char character : magic) header.u8(static_cast<std::uint8_t>(character));
    header.u32(version);
    header.u64(static_cast<std::uint64_t>(payload.size()));
    header.u32(fnv1a(payload));
    header.bytes.insert(header.bytes.end(), payload.begin(), payload.end());
    return R::success(std::move(header.bytes));
}

Result<std::vector<std::uint8_t>> unwrap_envelope(const std::vector<std::uint8_t>& file_bytes,
                                                  const Magic& magic, std::uint32_t version) {
    using R = Result<std::vector<std::uint8_t>>;
    if (file_bytes.size() < kEnvelopeHeaderSize)
        return R::failure(ErrorCode::InvalidArgument, "File is too small to contain a valid header");
    for (std::size_t i = 0; i < magic.size(); ++i) {
        if (file_bytes[i] != static_cast<std::uint8_t>(magic[i]))
            return R::failure(ErrorCode::InvalidArgument, "File magic is invalid");
    }
    const std::vector<std::uint8_t> header(file_bytes.begin() + static_cast<std::ptrdiff_t>(magic.size()),
                                           file_bytes.begin() + static_cast<std::ptrdiff_t>(kEnvelopeHeaderSize));
    ByteReader reader(header);
    std::uint32_t file_version = 0, expected_checksum = 0;
    std::uint64_t payload_size = 0;
    if (!reader.u32(file_version) || !reader.u64(payload_size) || !reader.u32(expected_checksum))
        return R::failure(ErrorCode::InvalidArgument, "File header is incomplete");
    if (file_version != version)
        return R::failure(ErrorCode::InvalidArgument, "File format version is not supported");
    if (payload_size != file_bytes.size() - kEnvelopeHeaderSize)
        return R::failure(ErrorCode::InvalidArgument, "Payload length does not match the file size");
    std::vector<std::uint8_t> payload(file_bytes.begin() + static_cast<std::ptrdiff_t>(kEnvelopeHeaderSize),
                                      file_bytes.end());
    if (fnv1a(payload) != expected_checksum)
        return R::failure(ErrorCode::InvalidArgument, "File checksum failed");
    return R::success(std::move(payload));
}

Result<void> write_file_atomic(const std::string& path, const std::vector<std::uint8_t>& bytes) {
    if (path.empty()) return Result<void>::failure(ErrorCode::InvalidArgument, "File path is empty");
    const std::filesystem::path destination(path);
    std::error_code error;
    if (destination.has_parent_path()) {
        std::filesystem::create_directories(destination.parent_path(), error);
        if (error) return Result<void>::failure(ErrorCode::InternalError, "Could not create directory: " + error.message());
    }
    std::filesystem::path temporary = destination;
    temporary += ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) return Result<void>::failure(ErrorCode::InternalError, "Could not open temporary file for writing");
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        output.flush();
        if (!output) {
            output.close();
            std::filesystem::remove(temporary, error);
            return Result<void>::failure(ErrorCode::InternalError, "Could not write the complete file");
        }
    }
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        const std::string message = error.message();
        std::error_code cleanup_error;
        std::filesystem::remove(temporary, cleanup_error);
        return Result<void>::failure(ErrorCode::InternalError, "Could not finalize file: " + message);
    }
    return Result<void>::success();
}

Result<std::vector<std::uint8_t>> read_file_limited(const std::string& path, std::uint64_t maximum_bytes) {
    using R = Result<std::vector<std::uint8_t>>;
    if (path.empty()) return R::failure(ErrorCode::InvalidArgument, "File path is empty");
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) return R::failure(ErrorCode::NotFound, "File could not be opened");
    const std::streamoff end = input.tellg();
    if (end < 0 || static_cast<std::uint64_t>(end) > maximum_bytes)
        return R::failure(ErrorCode::InvalidArgument, "File size is invalid or exceeds the limit");
    input.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input) return R::failure(ErrorCode::InternalError, "Could not read the complete file");
    return R::success(std::move(bytes));
}

} // namespace a3d::io
