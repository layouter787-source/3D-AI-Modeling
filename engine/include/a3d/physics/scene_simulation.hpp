#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/geometry/mesh.hpp"
#include "a3d/physics/physics_world.hpp"
#include "a3d/scene/scene.hpp"

namespace a3d {

// Returns the local-space bounds of a mesh asset, or nullopt when the asset is unknown.
using MeshBoundsProvider = std::function<std::optional<Aabb>(std::uint64_t mesh_asset)>;

// "Play mode" for a Scene. start() snapshots the transforms and builds a physics world from the entities that
// have both a rigid body and a visible mesh; advance() steps it and writes positions and rotations back into the
// scene; stop() restores every transform exactly as it was before start().
//
// Each body is a box sized from the mesh bounds times the entity scale (meshes are assumed centered on their
// origin). Entities that cannot be simulated are skipped and counted: those with a parent, with an unknown mesh,
// with an off-center mesh or with a degenerate scale. A static safety floor far below the scene catches anything
// that falls out of the world.
class SceneSimulation {
public:
    static constexpr float kSafetyFloorHeight = -50.0F;

    SceneSimulation(Scene& scene, MeshBoundsProvider bounds, physics::WorldSettings settings = {});

    Result<void> start();
    void stop();
    bool running() const noexcept { return world_ != nullptr; }

    // Advances by whole fixed steps (see PhysicsWorld::update). Returns the number of steps taken.
    Result<int> advance(float seconds);

    std::size_t simulated_count() const noexcept { return tracked_.size(); }
    std::size_t skipped_count() const noexcept { return skipped_; }

private:
    struct Tracked {
        EntityId entity;
        physics::BodyId body;
        Transform original;
        bool is_static;
    };

    Scene& scene_;
    MeshBoundsProvider bounds_;
    physics::WorldSettings settings_;
    std::unique_ptr<physics::PhysicsWorld> world_;
    std::vector<Tracked> tracked_;
    std::size_t skipped_{0};
};

} // namespace a3d
