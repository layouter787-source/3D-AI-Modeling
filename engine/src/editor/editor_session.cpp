#include "a3d/editor/editor_session.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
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

// Gizmo geometry is sized from the camera distance so it keeps a constant size on screen.
constexpr float kGizmoLengthPerDistance = 0.3F;
constexpr float kGizmoHitRadiusPerDistance = 0.07F;
constexpr float kGizmoThicknessPerDistance = 0.012F;
// An axis whose angle to the view ray is under about 8 degrees cannot be dragged reliably.
constexpr float kMinimumAxisDenominator = 0.02F;
constexpr float kMinimumGizmoDistance = 0.05F;

Vec3 axis_vector(GizmoAxis axis) {
    switch (axis) {
        case GizmoAxis::X: return {1.0F, 0.0F, 0.0F};
        case GizmoAxis::Y: return {0.0F, 1.0F, 0.0F};
        case GizmoAxis::Z: return {0.0F, 0.0F, 1.0F};
        case GizmoAxis::None: break;
    }
    return {0.0F, 0.0F, 0.0F};
}

Vec3 axis_color(GizmoAxis axis, bool active) {
    if (active) return {1.0F, 0.85F, 0.2F};
    switch (axis) {
        case GizmoAxis::X: return {0.93F, 0.27F, 0.30F};
        case GizmoAxis::Y: return {0.40F, 0.85F, 0.35F};
        case GizmoAxis::Z: return {0.30F, 0.50F, 0.95F};
        case GizmoAxis::None: break;
    }
    return {1.0F, 1.0F, 1.0F};
}

std::optional<Vec3> camera_eye(const Mat4& view) {
    const std::optional<Mat4> inverse = invert(view);
    if (!inverse) return std::nullopt;
    return Vec3{inverse->values[12], inverse->values[13], inverse->values[14]};
}

// Closest points between the ray (origin + s * direction) and the axis line (origin + t * axis).
// Returns false when the two are nearly parallel.
bool closest_to_axis(const Ray& ray, const Vec3& axis_origin, const Vec3& axis, float& s, float& t) {
    const Vec3 w0 = ray.origin - axis_origin;
    const float b = ray.direction.dot(axis);
    const float denominator = 1.0F - b * b;
    if (!(denominator >= kMinimumAxisDenominator)) return false;
    const float d = ray.direction.dot(w0);
    const float e = axis.dot(w0);
    s = (b * e - d) / denominator;
    t = (e - b * d) / denominator;
    return std::isfinite(s) && std::isfinite(t);
}

Vec3 translation_of(const Mat4& m) { return {m.values[12], m.values[13], m.values[14]}; }
} // namespace

EditorSession::EditorSession(Scene& scene, MeshBoundsProvider bounds, std::size_t history_capacity)
    : scene_(scene), bounds_(bounds), simulation_(scene, bounds), history_(history_capacity) {}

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

Result<void> EditorSession::reject_during_drag() const {
    if (drag_) return Result<void>::failure(ErrorCode::InvalidState, "A gizmo drag is in progress");
    if (simulation_.running()) return Result<void>::failure(ErrorCode::InvalidState, "The simulation is running");
    return Result<void>::success();
}

Result<EntityId> EditorSession::add_mesh_entity(const std::string& base_name, std::uint64_t mesh_asset,
                                                std::uint64_t material_asset, const NewEntityOptions& options) {
    if (const auto blocked = reject_during_drag(); !blocked)
        return Result<EntityId>::failure(blocked.error().code, blocked.error().message);
    auto command = std::make_unique<CreateEntityCommand>(scene_, unique_name(base_name));
    command->set_initial_mesh_renderer({mesh_asset, material_asset, true});
    if (options.rigid_body) command->set_initial_rigid_body(*options.rigid_body);
    if (options.transform) command->set_initial_transform(*options.transform);
    const CreateEntityCommand* created = command.get();
    const auto executed = history_.execute(std::move(command));
    if (!executed) return Result<EntityId>::failure(executed.error().code, executed.error().message);
    selected_ = created->entity();
    return Result<EntityId>::success(selected_);
}

Result<void> EditorSession::delete_selected() {
    if (const auto blocked = reject_during_drag(); !blocked) return blocked;
    const EntityId target = selected();
    if (!target.valid()) return Result<void>::failure(ErrorCode::InvalidState, "No entity is selected");
    auto command = make_delete_subtree_command(scene_, target);
    if (!command) return Result<void>::failure(command.error().code, command.error().message);
    return history_.execute(command.take_value());
}

Result<void> EditorSession::set_transform(EntityId entity, const Transform& transform) {
    if (const auto blocked = reject_during_drag(); !blocked) return blocked;
    return history_.execute(std::make_unique<SetTransformCommand>(scene_, entity, transform));
}

Result<void> EditorSession::set_rigid_body(EntityId entity, std::optional<RigidBodyComponent> body) {
    if (const auto blocked = reject_during_drag(); !blocked) return blocked;
    return history_.execute(std::make_unique<SetRigidBodyCommand>(scene_, entity, body));
}

Result<void> EditorSession::play() {
    gizmo_cancel();
    return simulation_.start();
}

void EditorSession::stop() { simulation_.stop(); }

Result<int> EditorSession::simulate(float frame_seconds) {
    if (!simulation_.running()) return Result<int>::success(0);
    return simulation_.advance(frame_seconds);
}

Result<void> EditorSession::undo() {
    if (const auto blocked = reject_during_drag(); !blocked) return blocked;
    return history_.undo();
}
Result<void> EditorSession::redo() {
    if (const auto blocked = reject_during_drag(); !blocked) return blocked;
    return history_.redo();
}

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

// ---- Transform gizmo -------------------------------------------------------------------------

void EditorSession::set_tool(EditorTool tool) {
    if (tool == tool_) return;
    gizmo_cancel();  // Never leave a half-finished drag behind when the tool changes.
    tool_ = tool;
}

std::vector<GizmoDrawItem> EditorSession::gizmo_draw_list(const Mat4& view) const {
    std::vector<GizmoDrawItem> items;
    const EntityId target = selected();
    if (tool_ != EditorTool::Move || !target.valid() || simulation_.running()) return items;
    const auto world = scene_.world_matrix(target);
    const std::optional<Vec3> eye = camera_eye(view);
    if (!world || !eye) return items;
    const Vec3 anchor = translation_of(world.value());
    const float distance = std::max((anchor - *eye).length(), kMinimumGizmoDistance);
    const float length = distance * kGizmoLengthPerDistance;
    const float thickness = distance * kGizmoThicknessPerDistance;
    for (const GizmoAxis axis : {GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z}) {
        const Vec3 direction = axis_vector(axis);
        const bool active = drag_ && drag_->axis == axis;
        const Vec3 color = axis_color(axis, active);
        const Vec3 shaft_scale{direction.x != 0.0F ? length : thickness, direction.y != 0.0F ? length : thickness,
                               direction.z != 0.0F ? length : thickness};
        items.push_back({Mat4::translation(anchor + direction * (length * 0.5F)) * Mat4::scale(shaft_scale), color});
        const float tip = thickness * 3.5F;
        items.push_back({Mat4::translation(anchor + direction * length) * Mat4::scale({tip, tip, tip}), color});
    }
    return items;
}

Result<bool> EditorSession::gizmo_begin(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                                        float viewport_width, float viewport_height) {
    if (drag_) return Result<bool>::failure(ErrorCode::InvalidState, "A gizmo drag is already in progress");
    const EntityId target = selected();
    if (tool_ != EditorTool::Move || !target.valid() || simulation_.running()) return Result<bool>::success(false);
    const auto ray = screen_ray(view, projection, x_pixels, y_pixels, viewport_width, viewport_height);
    if (!ray) return Result<bool>::failure(ray.error().code, ray.error().message);
    const auto world = scene_.world_matrix(target);
    const std::optional<Vec3> eye = camera_eye(view);
    if (!world || !eye) return Result<bool>::success(false);

    const Vec3 anchor = translation_of(world.value());
    const float distance = std::max((anchor - *eye).length(), kMinimumGizmoDistance);
    const float length = distance * kGizmoLengthPerDistance;
    const float hit_radius = distance * kGizmoHitRadiusPerDistance;

    GizmoAxis best_axis = GizmoAxis::None;
    float best_ray_distance = std::numeric_limits<float>::max();
    for (const GizmoAxis axis : {GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z}) {
        const Vec3 direction = axis_vector(axis);
        float s = 0.0F, t = 0.0F;
        if (!closest_to_axis(ray.value(), anchor, direction, s, t)) continue;  // Axis points along the view.
        t = std::clamp(t, 0.0F, length);
        const Vec3 on_axis = anchor + direction * t;
        s = std::max(0.0F, ray.value().direction.dot(on_axis - ray.value().origin));
        const Vec3 on_ray = ray.value().at(s);
        if ((on_ray - on_axis).length() <= hit_radius && s < best_ray_distance) {
            best_ray_distance = s;
            best_axis = axis;
        }
    }
    if (best_axis == GizmoAxis::None) return Result<bool>::success(false);

    float s = 0.0F, t = 0.0F;
    const Vec3 direction = axis_vector(best_axis);
    if (!closest_to_axis(ray.value(), anchor, direction, s, t)) return Result<bool>::success(false);

    Drag drag;
    drag.entity = target;
    drag.axis = best_axis;
    drag.axis_world = direction;
    drag.start_world_position = anchor;
    drag.start_parameter = t;  // Where along the axis the finger grabbed, so the object does not jump.
    drag.start_transform = scene_.find(target)->transform;
    const EntityId parent = scene_.find(target)->parent;
    if (parent.valid()) {
        const auto parent_world = scene_.world_matrix(parent);
        if (!parent_world) return Result<bool>::success(false);
        drag.parent_inverse = invert(parent_world.value());
        if (!drag.parent_inverse) return Result<bool>::success(false);  // Degenerate parent.
    }
    drag_ = drag;
    return Result<bool>::success(true);
}

Result<void> EditorSession::gizmo_drag(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                                       float viewport_width, float viewport_height) {
    if (!drag_) return Result<void>::failure(ErrorCode::InvalidState, "No gizmo drag is in progress");
    EntityData* data = scene_.find(drag_->entity);
    if (data == nullptr) {
        drag_.reset();
        return Result<void>::failure(ErrorCode::InvalidHandle, "The dragged entity no longer exists");
    }
    const auto ray = screen_ray(view, projection, x_pixels, y_pixels, viewport_width, viewport_height);
    if (!ray) return Result<void>::failure(ray.error().code, ray.error().message);
    float s = 0.0F, t = 0.0F;
    if (!closest_to_axis(ray.value(), drag_->start_world_position, drag_->axis_world, s, t))
        return Result<void>::success();  // View is along the axis right now: hold the last position.
    const Vec3 world_position = drag_->start_world_position + drag_->axis_world * (t - drag_->start_parameter);
    Vec3 local_position = world_position;
    if (drag_->parent_inverse) local_position = transform_point_affine(*drag_->parent_inverse, world_position);
    if (!local_position.is_finite()) return Result<void>::success();
    data->transform.position = local_position;
    return Result<void>::success();
}

Result<void> EditorSession::gizmo_end() {
    if (!drag_) return Result<void>::failure(ErrorCode::InvalidState, "No gizmo drag is in progress");
    const Drag drag = *drag_;
    drag_.reset();
    EntityData* data = scene_.find(drag.entity);
    if (data == nullptr) return Result<void>::failure(ErrorCode::InvalidHandle, "The dragged entity no longer exists");
    const Transform final_transform = data->transform;
    const bool moved = final_transform.position.x != drag.start_transform.position.x ||
                       final_transform.position.y != drag.start_transform.position.y ||
                       final_transform.position.z != drag.start_transform.position.z;
    if (!moved) return Result<void>::success();
    // Put the entity back, then record the move so that undo returns to exactly this starting state.
    data->transform = drag.start_transform;
    return history_.execute(std::make_unique<SetTransformCommand>(scene_, drag.entity, final_transform));
}

void EditorSession::gizmo_cancel() {
    if (!drag_) return;
    if (EntityData* data = scene_.find(drag_->entity)) data->transform = drag_->start_transform;
    drag_.reset();
}

} // namespace a3d
