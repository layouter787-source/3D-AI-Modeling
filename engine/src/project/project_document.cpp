#include "a3d/project/project_document.hpp"

#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>
#include <utility>

namespace a3d {
namespace {
constexpr std::array<char, 8> kMagic{{'A','3','D','P','R','J','0','1'}};
constexpr std::uint64_t kMaximumArchiveBytes = 256ULL * 1024ULL * 1024ULL;
constexpr std::uint32_t kMaximumAssets = 100000U;
constexpr std::uint32_t kMaximumStringBytes = 4096U;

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
    void string(const std::string& value) {
        u32(static_cast<std::uint32_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    }
    std::vector<std::uint8_t> bytes;
};

class ByteReader {
public:
    explicit ByteReader(const std::vector<std::uint8_t>& source) : bytes(source) {}

    bool u8(std::uint8_t& value) {
        if (offset >= bytes.size()) return false;
        value = bytes[offset++]; return true;
    }
    bool u32(std::uint32_t& value) {
        if (bytes.size() - offset < 4) return false;
        value = 0;
        for (unsigned int shift = 0; shift < 32; shift += 8)
            value |= static_cast<std::uint32_t>(bytes[offset++]) << shift;
        return true;
    }
    bool u64(std::uint64_t& value) {
        if (bytes.size() - offset < 8) return false;
        value = 0;
        for (unsigned int shift = 0; shift < 64; shift += 8)
            value |= static_cast<std::uint64_t>(bytes[offset++]) << shift;
        return true;
    }
    bool string(std::string& value) {
        std::uint32_t length = 0;
        if (!u32(length) || length > kMaximumStringBytes || bytes.size() - offset < length) return false;
        value.assign(reinterpret_cast<const char*>(bytes.data() + offset), length);
        offset += length;
        return true;
    }
    bool finished() const noexcept { return offset == bytes.size(); }

private:
    const std::vector<std::uint8_t>& bytes;
    std::size_t offset{0};
};

std::uint32_t checksum(const std::vector<std::uint8_t>& bytes) {
    std::uint32_t value = 2166136261U;
    for (const std::uint8_t byte : bytes) {
        value ^= byte;
        value *= 16777619U;
    }
    return value;
}

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (unsigned int shift = 0; shift < 32; shift += 8)
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
}
void append_u64(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    for (unsigned int shift = 0; shift < 64; shift += 8)
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFULL));
}

bool read_u32(const std::vector<std::uint8_t>& bytes, std::size_t& offset, std::uint32_t& value) {
    if (bytes.size() - offset < 4) return false;
    value = 0;
    for (unsigned int shift = 0; shift < 32; shift += 8)
        value |= static_cast<std::uint32_t>(bytes[offset++]) << shift;
    return true;
}
bool read_u64(const std::vector<std::uint8_t>& bytes, std::size_t& offset, std::uint64_t& value) {
    if (bytes.size() - offset < 8) return false;
    value = 0;
    for (unsigned int shift = 0; shift < 64; shift += 8)
        value |= static_cast<std::uint64_t>(bytes[offset++]) << shift;
    return true;
}
} // namespace

ProjectDocument::ProjectDocument(std::string name) : name_(std::move(name)) {
    if (name_.empty() || name_.size() > kMaximumStringBytes ||
        name_.find(char(0)) != std::string::npos)
        name_ = "Untitled";
}

Result<void> ProjectDocument::set_name(std::string name) {
    if (name.empty() || name.size() > kMaximumStringBytes ||
        name.find(char(0)) != std::string::npos)
        return Result<void>::failure(ErrorCode::InvalidArgument,
                                     "Project name must contain 1 to 4096 bytes and no NUL character");
    name_ = std::move(name);
    return Result<void>::success();
}

Result<void> ProjectDocument::set_settings(ProjectSettings settings) {
    if (settings.frames_per_second < 1 || settings.frames_per_second > 240 ||
        !std::isfinite(settings.meters_per_unit) || settings.meters_per_unit <= 0.0F) {
        return Result<void>::failure(ErrorCode::InvalidArgument, "Project settings are outside supported ranges");
    }
    settings_ = settings;
    return Result<void>::success();
}

Result<void> ProjectDocument::add_asset(ProjectAsset asset) {
    const auto kind = static_cast<std::uint8_t>(asset.kind);
    if (asset.id == 0 || kind < static_cast<std::uint8_t>(AssetKind::Mesh) ||
        kind > static_cast<std::uint8_t>(AssetKind::Reference) ||
        !is_safe_relative_path(asset.relative_path))
        return Result<void>::failure(ErrorCode::InvalidArgument, "Asset ID, kind or relative path is invalid");
    for (const ProjectAsset& existing : assets_) {
        if (existing.id == asset.id || existing.relative_path == asset.relative_path)
            return Result<void>::failure(ErrorCode::InvalidArgument, "Asset ID and path must be unique within a project");
    }
    if (assets_.size() >= kMaximumAssets)
        return Result<void>::failure(ErrorCode::CapacityExceeded, "Project reached its asset limit");
    assets_.push_back(std::move(asset));
    return Result<void>::success();
}

Result<void> ProjectDocument::remove_asset(std::uint64_t asset_id) {
    for (auto iterator = assets_.begin(); iterator != assets_.end(); ++iterator) {
        if (iterator->id == asset_id) {
            assets_.erase(iterator);
            return Result<void>::success();
        }
    }
    return Result<void>::failure(ErrorCode::NotFound, "Asset ID was not found in this project");
}

bool ProjectDocument::is_safe_relative_path(const std::string& value) {
    if (value.empty() || value.size() > kMaximumStringBytes ||
        value.find(char(92)) != std::string::npos || value.find(':') != std::string::npos ||
        value.find(char(0)) != std::string::npos)
        return false;
    const std::filesystem::path path(value);
    if (path.is_absolute() || path.has_root_name() || path.has_root_directory()) return false;
    for (const auto& part : path) {
        if (part == ".." || part == ".") return false;
    }
    return true;
}

Result<void> ProjectArchive::save(const std::string& file_path, const ProjectDocument& document) {
    if (file_path.empty()) return Result<void>::failure(ErrorCode::InvalidArgument, "Project file path is empty");
    ByteWriter payload;
    payload.string(document.name());
    payload.u32(document.settings().frames_per_second);
    std::uint32_t unit_scale_bits = 0;
    static_assert(sizeof(unit_scale_bits) == sizeof(document.settings().meters_per_unit), "float must be 32-bit");
    std::memcpy(&unit_scale_bits, &document.settings().meters_per_unit, sizeof(unit_scale_bits));
    payload.u32(unit_scale_bits);
    payload.u32(static_cast<std::uint32_t>(document.assets().size()));
    for (const ProjectAsset& asset : document.assets()) {
        payload.u64(asset.id);
        payload.u8(static_cast<std::uint8_t>(asset.kind));
        payload.string(asset.relative_path);
    }

    if (payload.bytes.size() > kMaximumArchiveBytes)
        return Result<void>::failure(ErrorCode::CapacityExceeded, "Project archive exceeds the supported size");

    std::vector<std::uint8_t> archive;
    archive.reserve(kMagic.size() + 4 + 8 + 4 + payload.bytes.size());
    for (const char character : kMagic) archive.push_back(static_cast<std::uint8_t>(character));
    append_u32(archive, format_version);
    append_u64(archive, static_cast<std::uint64_t>(payload.bytes.size()));
    append_u32(archive, checksum(payload.bytes));
    archive.insert(archive.end(), payload.bytes.begin(), payload.bytes.end());

    const std::filesystem::path destination(file_path);
    std::error_code error;
    if (destination.has_parent_path()) {
        std::filesystem::create_directories(destination.parent_path(), error);
        if (error) return Result<void>::failure(ErrorCode::InternalError, "Could not create project directory: " + error.message());
    }
    std::filesystem::path temporary = destination;
    temporary += ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) return Result<void>::failure(ErrorCode::InternalError, "Could not open temporary project file for writing");
        output.write(reinterpret_cast<const char*>(archive.data()), static_cast<std::streamsize>(archive.size()));
        output.flush();
        if (!output) {
            output.close();
            std::filesystem::remove(temporary, error);
            return Result<void>::failure(ErrorCode::InternalError, "Could not write the complete project archive");
        }
    }
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        const std::string rename_error = error.message();
        std::error_code cleanup_error;
        std::filesystem::remove(temporary, cleanup_error);
        return Result<void>::failure(ErrorCode::InternalError,
                                     "Could not finalize project archive: " + rename_error);
    }
    return Result<void>::success();
}

Result<ProjectDocument> ProjectArchive::load(const std::string& file_path) {
    if (file_path.empty()) return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project file path is empty");
    std::ifstream input(file_path, std::ios::binary | std::ios::ate);
    if (!input) return Result<ProjectDocument>::failure(ErrorCode::NotFound, "Project file could not be opened");
    const std::streamoff end = input.tellg();
    constexpr std::size_t header_size = 8 + 4 + 8 + 4;
    if (end < static_cast<std::streamoff>(header_size) ||
        static_cast<std::uint64_t>(end) > kMaximumArchiveBytes + header_size) {
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project archive size is invalid");
    }
    input.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input) return Result<ProjectDocument>::failure(ErrorCode::InternalError, "Could not read the complete project archive");

    std::size_t offset = 0;
    for (const char expected : kMagic) {
        if (bytes[offset++] != static_cast<std::uint8_t>(expected))
            return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project archive magic is invalid");
    }
    std::uint32_t version = 0, expected_checksum = 0;
    std::uint64_t payload_size = 0;
    if (!read_u32(bytes, offset, version) || !read_u64(bytes, offset, payload_size) ||
        !read_u32(bytes, offset, expected_checksum)) {
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project archive header is incomplete");
    }
    if (version != format_version)
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project format version is not supported");
    if (payload_size != bytes.size() - offset)
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project payload length does not match the file size");

    std::vector<std::uint8_t> payload(bytes.begin() + static_cast<std::ptrdiff_t>(offset), bytes.end());
    if (checksum(payload) != expected_checksum)
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project archive checksum failed");

    ByteReader reader(payload);
    std::string project_name;
    std::uint32_t fps = 0, unit_scale_bits = 0, asset_count = 0;
    if (!reader.string(project_name) || !reader.u32(fps) || !reader.u32(unit_scale_bits) || !reader.u32(asset_count) ||
        asset_count > kMaximumAssets) {
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project metadata is malformed");
    }
    float meters_per_unit = 0.0F;
    std::memcpy(&meters_per_unit, &unit_scale_bits, sizeof(meters_per_unit));
    ProjectDocument document;
    const auto renamed = document.set_name(project_name);
    const auto configured = document.set_settings(ProjectSettings{fps, meters_per_unit});
    if (!renamed || !configured)
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project settings failed validation");

    for (std::uint32_t index = 0; index < asset_count; ++index) {
        std::uint64_t id = 0;
        std::uint8_t kind_value = 0;
        std::string path;
        if (!reader.u64(id) || !reader.u8(kind_value) || !reader.string(path) ||
            kind_value < static_cast<std::uint8_t>(AssetKind::Mesh) ||
            kind_value > static_cast<std::uint8_t>(AssetKind::Reference)) {
            return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project asset record is malformed");
        }
        const auto added = document.add_asset(ProjectAsset{id, static_cast<AssetKind>(kind_value), std::move(path)});
        if (!added) return Result<ProjectDocument>::failure(added.error().code, added.error().message);
    }
    if (!reader.finished())
        return Result<ProjectDocument>::failure(ErrorCode::InvalidArgument, "Project archive contains unexpected trailing data");
    return Result<ProjectDocument>::success(std::move(document));
}

} // namespace a3d
