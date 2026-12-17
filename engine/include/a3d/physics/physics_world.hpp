#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/math/geometry.hpp"
#include "a3d/math/quaternion.hpp"
#include "a3d/math/vector3.hpp"

// 3D rigid body physics: spheres, oriented boxes and static planes, with a sweep-and-prune broadphase,
// SAT-based narrowphase, a sequential impulse solver (friction, restitution, warm starting) and a fixed
// timestep. Conventions follow docs/adr/ADR-003-coordinate-conventions.md (right-handed, +Y up, meters,
// kilograms, seconds).
// Not implemented yet: sleeping, joints and constraints, continuous collision detection, compound and
// mesh shapes. See docs/PHYSICS.md for measured behavior and known limits.
namespace a3d::physics {

struct BodyId {
    std::uint32_t index{0xFFFFFFFFU};
    std::uint32_t generation{0};
    constexpr bool valid() const noexcept { return index != 0xFFFFFFFFU; }
    constexpr bool operator==(const BodyId& other) const noexcept {
        return index == other.index && generation == other.generation;
    }
    constexpr bool operator!=(const BodyId& other) const noexcept { return !(*this == other); }
};

enum class ShapeType { Sphere, Box, Plane };

struct Shape {
    ShapeType type{ShapeType::Sphere};
    float radius{0.5F};                    // Sphere
    Vec3 half_extents{0.5F, 0.5F, 0.5F};   // Box
    Vec3 normal{0.0F, 1.0F, 0.0F};         // Plane: points p with dot(normal, p) == offset
    float offset{0.0F};

    static Shape sphere(float radius_value) { Shape s; s.type = ShapeType::Sphere; s.radius = radius_value; return s; }
    static Shape box(const Vec3& half) { Shape s; s.type = ShapeType::Box; s.half_extents = half; return s; }
    static Shape plane(const Vec3& plane_normal, float plane_offset) {
        Shape s; s.type = ShapeType::Plane; s.normal = plane_normal; s.offset = plane_offset; return s;
    }
};

struct BodyDesc {
    Shape shape;
    Vec3 position{0.0F, 0.0F, 0.0F};
    Quaternion rotation{Quaternion::identity()};
    Vec3 linear_velocity{0.0F, 0.0F, 0.0F};
    Vec3 angular_velocity{0.0F, 0.0F, 0.0F};
    float mass{1.0F};  // Zero or negative makes the body static. Planes must be static.
    float restitution{0.2F};
    float friction{0.5F};
    float linear_damping{0.01F};
    float angular_damping{0.05F};
};

struct BodyState {
    Vec3 position;
    Quaternion rotation;
    Vec3 linear_velocity;
    Vec3 angular_velocity;
    bool is_static{false};
};

struct Contact {
    BodyId a, b;
    Vec3 point;
    Vec3 normal;  // Unit length, points from a towards b.
    float penetration{0.0F};
    // Identifies which part of the shapes touches (for example a box vertex), so the solver can carry
    // impulses from one step to the next for the same contact.
    std::uint32_t feature{0};
};

struct RaycastHit {
    BodyId body;
    float distance{0.0F};
    Vec3 point;
    Vec3 normal;
};

struct WorldSettings {
    Vec3 gravity{0.0F, -9.81F, 0.0F};
    float fixed_step{1.0F / 60.0F};
    int max_steps_per_update{8};   // Protects against the spiral of death after a long frame.
    int solver_iterations{20};
    float penetration_slop{0.005F};
    float correction_factor{0.2F};
    float max_correction_speed{4.0F};  // Caps how far overlap is pushed out in one step (speed * step).
    float restitution_threshold{1.0F};  // Slower impacts do not bounce.
    std::size_t max_bodies{100000};
};

class PhysicsWorld {
public:
    explicit PhysicsWorld(const WorldSettings& settings = {});

    Result<BodyId> create_body(const BodyDesc& desc);
    Result<void> destroy_body(BodyId body);
    bool exists(BodyId body) const noexcept;
    std::size_t body_count() const noexcept { return alive_count_; }
    std::optional<BodyState> state(BodyId body) const;

    Result<void> set_position(BodyId body, const Vec3& position);
    Result<void> set_linear_velocity(BodyId body, const Vec3& velocity);
    // Applies an instantaneous impulse at a world-space point. Static bodies ignore it.
    Result<void> apply_impulse(BodyId body, const Vec3& impulse, const Vec3& world_point);

    // Advances by whole fixed steps, keeping the remainder for the next call. Returns the steps taken.
    int update(float frame_seconds);
    // Advances exactly one step of the given length.
    void step(float seconds);

    // Contacts found by the most recent step.
    const std::vector<Contact>& contacts() const noexcept { return contacts_; }
    // Body pairs whose bounding boxes overlap right now (for diagnostics and tests).
    std::vector<std::pair<BodyId, BodyId>> broadphase_pairs() const;
    std::optional<RaycastHit> raycast(const Ray& ray, float max_distance) const;

    const WorldSettings& settings() const noexcept { return settings_; }

private:
    struct Body {
        std::uint32_t generation{1};
        bool alive{false};
        Shape shape;
        Vec3 position;
        Quaternion rotation;
        Vec3 linear_velocity;
        Vec3 angular_velocity;
        float inverse_mass{0.0F};
        Vec3 inverse_inertia_local;  // Diagonal of the inverse inertia tensor in body space.
        float restitution{0.2F};
        float friction{0.5F};
        float linear_damping{0.0F};
        float angular_damping{0.0F};
    };

    struct CachedImpulse {
        float normal{0.0F};
        Vec3 friction;  // World-space friction impulse.
    };

    BodyId id_of(std::size_t index) const noexcept;
    Body* find(BodyId body) noexcept;
    const Body* find(BodyId body) const noexcept;
    std::vector<std::pair<std::size_t, std::size_t>> find_pairs() const;
    void collide(std::size_t first, std::size_t second);
    void solve();
    void correct_positions(float seconds);

    WorldSettings settings_;
    std::vector<Body> bodies_;
    std::vector<std::uint32_t> free_indices_;
    std::size_t alive_count_{0};
    float accumulator_{0.0F};
    std::vector<Contact> contacts_;
    // Impulses from the previous step by (a, a generation, b, b generation, feature): warm starting.
    std::map<std::array<std::uint32_t, 5>, CachedImpulse> cache_;
};

} // namespace a3d::physics
