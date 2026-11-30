#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "a3d/core/entity_id.hpp"
#include "a3d/core/result.hpp"
#include "a3d/scene/transform.hpp"

namespace a3d {
struct MeshRendererComponent {
    std::uint64_t mesh_asset{0}, material_asset{0};
    bool visible{true};
};
struct CameraComponent {
    float vertical_fov_degrees{60.0F};
    float near_clip{0.05F}, far_clip{1000.0F};
    bool primary{false};
};
enum class LightType { Directional, Point, Spot };
struct LightComponent {
    LightType type{LightType::Point};
    Vec3 color{1.0F,1.0F,1.0F};
    float intensity{1.0F}, range{10.0F};
};
struct EntityData {
    std::string name;
    Transform transform;
    EntityId parent{};
    std::vector<EntityId> children;
    std::optional<MeshRendererComponent> mesh_renderer;
    std::optional<CameraComponent> camera;
    std::optional<LightComponent> light;
};

class Scene {
public:
    explicit Scene(std::string name="Scene");
    const std::string& name() const noexcept { return name_; }
    void set_name(std::string name);
    EntityId create_entity(std::string name="Entity");
    Result<void> destroy_entity(EntityId entity);
    Result<void> set_parent(EntityId child,EntityId parent);
    Result<void> set_local_transform(EntityId entity,const Transform& transform);
    Result<Mat4> world_matrix(EntityId entity) const;
    Result<void> set_mesh_renderer(EntityId entity,MeshRendererComponent component);
    Result<void> set_camera(EntityId entity,CameraComponent component);
    Result<void> set_light(EntityId entity,LightComponent component);
    EntityData* find(EntityId entity) noexcept;
    const EntityData* find(EntityId entity) const noexcept;
    std::vector<EntityId> entities() const;
    std::size_t entity_count() const noexcept { return alive_count_; }
private:
    struct Slot { std::uint32_t generation{1}; bool alive{false}; EntityData data; };
    bool is_ancestor(EntityId possible_ancestor,EntityId entity) const noexcept;
    void detach_from_parent(EntityId entity,EntityData& data) noexcept;
    std::string name_;
    std::vector<Slot> slots_;
    std::vector<std::uint32_t> free_indices_;
    std::size_t alive_count_{0};
};
} // namespace a3d
