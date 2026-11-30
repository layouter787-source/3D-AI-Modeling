#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "a3d/core/result.hpp"

namespace a3d {

enum class AssetKind : std::uint8_t { Mesh = 1, Material = 2, Texture = 3, Environment = 4, Reference = 5 };

struct ProjectAsset {
    std::uint64_t id{0};
    AssetKind kind{AssetKind::Mesh};
    std::string relative_path;
};

struct ProjectSettings {
    std::uint32_t frames_per_second{24};
    float meters_per_unit{1.0F};
};

class ProjectDocument {
public:
    explicit ProjectDocument(std::string name = "Untitled");

    const std::string& name() const noexcept { return name_; }
    const ProjectSettings& settings() const noexcept { return settings_; }
    const std::vector<ProjectAsset>& assets() const noexcept { return assets_; }

    Result<void> set_name(std::string name);
    Result<void> set_settings(ProjectSettings settings);
    Result<void> add_asset(ProjectAsset asset);
    Result<void> remove_asset(std::uint64_t asset_id);

private:
    static bool is_safe_relative_path(const std::string& path);

    std::string name_;
    ProjectSettings settings_;
    std::vector<ProjectAsset> assets_;
};

class ProjectArchive {
public:
    static constexpr std::uint32_t format_version = 1;
    static Result<void> save(const std::string& file_path, const ProjectDocument& document);
    static Result<ProjectDocument> load(const std::string& file_path);
};

} // namespace a3d
