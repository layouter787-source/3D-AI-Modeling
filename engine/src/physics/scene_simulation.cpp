#include "a3d/physics/scene_simulation.hpp"

#include <cmath>
#include <utility>

namespace a3d {

SceneSimulation::SceneSimulation(Scene& scene, MeshBoundsProvider bounds, physics::WorldSettings settings)
    : scene_(scene), bounds_(std::move(bounds)), settings_(settings) {}

Result<void> SceneSimulation::start() {
    if (world_) return Result<void>::failure(ErrorCode::InvalidState, "The simulation is already running");
    if (!bounds_) return Result<void>::failure(ErrorCode::InvalidState, "No mesh bounds provider is available");

    auto world = std::make_unique<physics::PhysicsWorld>(settings_);
    std::vector<Tracked> tracked;
    std::size_t skipped = 0;

    physics::BodyDesc floor;
    floor.shape = physics::Shape::plane({0.0F, 1.0F, 0.0F}, kSafetyFloorHeight);
    floor.mass = 0.0F;
    floor.restitution = 0.0F;
    if (!world->create_body(floor)) return Result<void>::failure(ErrorCode::InternalError, "Could not create the safety floor");

    for (const EntityId id : scene_.entities()) {
        const EntityData* data = scene_.find(id);
        if (data == nullptr || !data->rigid_body || !data->mesh_renderer) continue;
        const RigidBodyComponent& body = *data->rigid_body;
        const std::optional<Aabb> bounds = bounds_(data->mesh_renderer->mesh_asset);
        if (data->parent.valid() || !bounds || !bounds->valid) { ++skipped; continue; }

        const Vec3 size = bounds->maximum - bounds->minimum;
        const Vec3 center = (bounds->maximum + bounds->minimum) * 0.5F;
        const Vec3& scale = data->transform.scale;
        const Vec3 half{std::fabs(scale.x) * size.x * 0.5F, std::fabs(scale.y) * size.y * 0.5F,
                        std::fabs(scale.z) * size.z * 0.5F};
        const float largest = std::fmax(size.x, std::fmax(size.y, size.z));
        const bool centered = center.length() <= 1.0e-3F * std::fmax(largest, 1.0F);
        if (!centered || half.x < 1.0e-4F || half.y < 1.0e-4F || half.z < 1.0e-4F) { ++skipped; continue; }

        physics::BodyDesc desc;
        desc.shape = physics::Shape::box(half);
        desc.position = data->transform.position;
        desc.rotation = data->transform.rotation;
        desc.mass = body.is_static ? 0.0F : body.mass;
        desc.restitution = body.restitution;
        desc.friction = body.friction;
        const auto created = world->create_body(desc);
        if (!created) { ++skipped; continue; }
        tracked.push_back({id, created.value(), data->transform, body.is_static});
    }

    world_ = std::move(world);
    tracked_ = std::move(tracked);
    skipped_ = skipped;
    return Result<void>::success();
}

void SceneSimulation::stop() {
    for (const Tracked& item : tracked_)
        if (EntityData* data = scene_.find(item.entity)) data->transform = item.original;
    tracked_.clear();
    world_.reset();
    skipped_ = 0;
}

Result<int> SceneSimulation::advance(float seconds) {
    if (!world_) return Result<int>::failure(ErrorCode::InvalidState, "The simulation is not running");
    const int steps = world_->update(seconds);
    if (steps == 0) return Result<int>::success(0);
    for (const Tracked& item : tracked_) {
        if (item.is_static) continue;
        EntityData* data = scene_.find(item.entity);
        const std::optional<physics::BodyState> state = world_->state(item.body);
        if (data == nullptr || !state) continue;
        data->transform.position = state->position;
        data->transform.rotation = state->rotation;
    }
    return Result<int>::success(steps);
}

} // namespace a3d
