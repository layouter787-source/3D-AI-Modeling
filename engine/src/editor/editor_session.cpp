#include "a3d/editor/editor_session.hpp"

#include <algorithm>
#include <limits>
#include <utility>
#include "a3d/editor/scene_commands.hpp"
#include "a3d/math/geometry.hpp"

namespace a3d {
namespace {
// World matrices are affine (translation, rotation, scale), so w stays 1 and the last row is ignored.
Vec3 transform_point_affine(const Mat4& m, const Vec3& p) {
    return {m.values[0] * p.x + m.values[4] * p.y + m.values[8] * p.z + m.values[12],
            m.values[1] * p.x + m.values[5] * p.y + m.values[9] * p.z + m.values[13],
            m.values[2] * p.x + m.values[6] * p.y + m.values[10] * p.z + m.values[14]};
}
Vec3 transform_vector_affine(const Mat4& m, const Vec3& v) {
    return {m.values[0] * v.x + m.values[4] * v.y + m.values[8] * v.z,
            m.values[1] * v.x + m.values[5] * v.y + m.values[9] * v.z,
            m.values[2] * v.x + m.values[6] * v.y + m.values[10] * v.z};
}
} // namespace

EditorSession::EditorSession(Scene& scene, MeshBoundsProvider bounds, std::size_t history_capacity)
    : scene_(scene), bounds_(std::move(bounds)), history_(history_capacity) {}

std::string EditorSession::unique_name(const std::string& base) const {
    const std::vector<EntityId> ids = scene_.entities();
    const auto taken = [&](const std::string& candidate) {
        for (const EntityId id : ids) {
            const EntityData* data = scene_.find(id);
            if (data != nullptr && data->name == candidate) return true;
        }
        return false;
    };
    if (!taken(base)) return base;
    for (unsigned int suffix = 1; suffix < 100000U; ++suffix) {
        std::string number = std::to_string(suffix);
        if (number.size() < 3) number.insert(0, 3 - number.size(), '0');
        const std::string candidate = base + "." + number;
        if (!taken(candidate)) return candidate;
    }
    return base;
}

Result<EntityId> EditorSession::add_mesh_entity(const std::string& base_name, std::uint64_t mesh_asset,
                                                std::uint64_t material_asset) {
    auto command = std::make_unique<CreateEntityCommand>(scene_, unique_name(base_name));
    command->set_initial_mesh_renderer({mesh_asset, material_asset, true});
    const CreateEntityCommand* created = command.get();
    const auto executed = history_.execute(std::move(command));
    if (!executed) return Result<EntityId>::failure(executed.error().code, executed.error().message);
    selected_ = created->entity();
    return Result<EntityId>::success(selected_);
}

Result<void> EditorSession::delete_selected() {
    const EntityId target = selected();
    if (!target.valid()) return Result<void>::failure(ErrorCode::InvalidState, "No entity is selected");
    auto command = make_delete_subtree_command(scene_, target);
    if (!command) return Result<void>::failure(command.error().code, command.error().message);
    return history_.execute(command.take_value());
}

Result<void> EditorSession::set_transform(EntityId entity, const Transform& transform) {
    return history_.execute(std::make_unique<SetTransformCommand>(scene_, entity, transform));
}

Result<void> EditorSession::undo() { return history_.undo(); }
Result<void> EditorSession::redo() { return history_.redo(); }

Result<void> EditorSession::select(EntityId entity) {
    if (scene_.find(entity) == nullptr)
        return Result<void>::failure(ErrorCode::InvalidHandle, "Entity handle is stale or invalid");
    selected_ = entity;
    return Result<void>::success();
}

EntityId EditorSession::selected() const noexcept {
    return scene_.find(selected_) != nullptr ? selected_ : EntityId{};
}

Result<EntityId> EditorSession::pick(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                                     float viewport_width, float viewport_height) const {
    const auto world_ray = screen_ray(view, projection, x_pixels, y_pixels, viewport_width, viewport_height);
    if (!world_ray) return Result<EntityId>::failure(world_ray.error().code, world_ray.error().message);

    EntityId best;
    float best_distance = std::numeric_limits<float>::max();
    for (const EntityId id : scene_.entities()) {
        const EntityData* data = scene_.find(id);
        if (data == nullptr || !data->mesh_renderer || !data->mesh_renderer->visible || !bounds_) continue;
        const std::optional<Aabb> bounds = bounds_(data->mesh_renderer->mesh_asset);
        if (!bounds || !bounds->valid) continue;
        const auto world = scene_.world_matrix(id);
        if (!world) continue;
        const std::optional<Mat4> inverse = invert(world.value());
        if (!inverse) continue;  // Degenerate (for example zero scale): nothing to pick.
        // Test in the mesh's local space so rotated and non-uniformly scaled objects use their oriented
        // box. The direction is deliberately not normalized: the ray parameter then equals world distance.
        const Ray local{transform_point_affine(*inverse, world_ray.value().origin),
                        transform_vector_affine(*inverse, world_ray.value().direction)};
        const auto hit = intersect_ray_aabb(local, bounds->minimum, bounds->maximum);
        if (hit && *hit < best_distance) {
            best_distance = *hit;
            best = id;
        }
    }
    return Result<EntityId>::success(best);
}

Result<bool> EditorSession::select_at(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                                      float viewport_width, float viewport_height) {
    const auto hit = pick(view, projection, x_pixels, y_pixels, viewport_width, viewport_height);
    if (!hit) return Result<bool>::failure(hit.error().code, hit.error().message);
    selected_ = hit.value();  // An invalid id on a miss clears the selection.
    return Result<bool>::success(hit.value().valid());
}

std::vector<EditorDrawItem> EditorSession::draw_list() const {
    std::vector<EditorDrawItem> items;
    const EntityId current = selected();
    for (const EntityId id : scene_.entities()) {
        const EntityData* data = scene_.find(id);
        if (data == nullptr || !data->mesh_renderer || !data->mesh_renderer->visible) continue;
        const auto world = scene_.world_matrix(id);
        if (!world) continue;
        items.push_back({id, data->mesh_renderer->mesh_asset, world.value(), id == current});
    }
    return items;
}

} // namespace a3d
