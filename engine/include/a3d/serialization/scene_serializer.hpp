#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/scene/scene.hpp"

namespace a3d {

// Versioned, deterministic binary serialization of a Scene (magic "A3DSCN01").
// Entity handles are not persisted: entities are stored in slot order and referenced by
// their position in the file, so a loaded scene gets fresh, dense handles.
// Loading parses into a staging area, validates everything, and only then builds the Scene.
class SceneSerializer {
public:
    static constexpr std::uint32_t format_version = 1;
    static constexpr std::uint32_t maximum_entities = 1000000U;
    static constexpr std::uint64_t maximum_payload_bytes = 256ULL * 1024ULL * 1024ULL;

    static Result<std::vector<std::uint8_t>> to_bytes(const Scene& scene);
    static Result<Scene> from_bytes(const std::vector<std::uint8_t>& bytes);
    static Result<void> save(const std::string& file_path, const Scene& scene);
    static Result<Scene> load(const std::string& file_path);
};

} // namespace a3d
