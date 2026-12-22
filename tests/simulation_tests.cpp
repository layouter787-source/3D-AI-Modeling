#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include "a3d/camera/orbit_camera.hpp"
#include "a3d/editor/editor_session.hpp"
#include "a3d/math/geometry.hpp"
#include "a3d/serialization/binary_io.hpp"
#include "a3d/serialization/scene_serializer.hpp"

using namespace a3d;

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}
bool near(float a, float b, float e) { return std::fabs(a - b) <= e; }

constexpr std::uint64_t kCube = 1;
using Bytes = std::vector<std::uint8_t>;

MeshBoundsProvider cube_bounds() {
    const Aabb bounds = make_primitive(PrimitiveType::Cube).value().bounds();
    return [bounds](std::uint64_t asset) -> std::optional<Aabb> {
        if (asset == kCube) return bounds;
        return std::nullopt;
    };
}

Bytes state_of(const Scene& scene) {
    auto bytes = SceneSerializer::to_bytes(scene);
    return bytes ? bytes.value() : Bytes{};
}

RigidBodyComponent dynamic_body(float mass = 1.0F) { return {false, mass, 0.0F, 0.6F}; }
RigidBodyComponent static_body() { return {true, 1.0F, 0.0F, 0.6F}; }

EntityId add_cube(Scene& scene, const char* name, const Vec3& position, const Vec3& scale,
                  std::optional<RigidBodyComponent> body) {
    const EntityId id = scene.create_entity(name);
    Transform t;
    t.position = position;
    t.scale = scale;
    (void)scene.set_local_transform(id, t);
    (void)scene.set_mesh_renderer(id, {kCube, 0, true});
    if (body) (void)scene.set_rigid_body(id, body);
    return id;
}

// A wide static slab (top at y = 0.25) plus helpers.
EntityId add_ground(Scene& scene) { return add_cube(scene, "Ground", {0, 0, 0}, {10, 0.5F, 10}, static_body()); }

void advance_seconds(SceneSimulation& sim, float seconds) {
    const int frames = static_cast<int>(seconds * 60.0F + 0.5F);
    for (int i = 0; i < frames; ++i) (void)sim.advance(1.0F / 60.0F);
}
} // namespace

int main() {
    {   // Component validation
        Scene scene("S");
        const EntityId e = scene.create_entity("E");
        check(static_cast<bool>(scene.set_rigid_body(e, dynamic_body(2.0F))) && scene.find(e)->rigid_body, "A valid rigid body is stored");
        check(!scene.set_rigid_body(e, RigidBodyComponent{false, 0.0F, 0.2F, 0.5F}), "A dynamic body with zero mass is rejected");
        check(!scene.set_rigid_body(e, RigidBodyComponent{false, -1.0F, 0.2F, 0.5F}), "A negative mass is rejected");
        check(!scene.set_rigid_body(e, RigidBodyComponent{false, 1.0F, 1.5F, 0.5F}), "Restitution above 1 is rejected");
        check(!scene.set_rigid_body(e, RigidBodyComponent{false, 1.0F, 0.2F, -0.1F}), "Negative friction is rejected");
        check(!scene.set_rigid_body(e, RigidBodyComponent{false, std::numeric_limits<float>::quiet_NaN(), 0.2F, 0.5F}), "A NaN mass is rejected");
        check(static_cast<bool>(scene.set_rigid_body(e, RigidBodyComponent{true, 0.0F, 0.0F, 0.5F})), "A static body does not need a mass");
        check(scene.find(e)->rigid_body->is_static, "A failed update leaves the previous component untouched");
        check(static_cast<bool>(scene.set_rigid_body(e, std::nullopt)) && !scene.find(e)->rigid_body, "Passing nullopt removes the component");
        check(!scene.set_rigid_body(EntityId{9, 1}, dynamic_body()), "A stale handle is rejected");
    }
    {   // Saving and reopening
        Scene scene("Physics");
        const EntityId a = add_cube(scene, "Crate", {1, 2, 3}, {1, 1, 1}, RigidBodyComponent{false, 4.5F, 0.3F, 0.7F});
        const EntityId b = add_ground(scene);
        auto bytes = SceneSerializer::to_bytes(scene);
        check(static_cast<bool>(bytes), "A scene with rigid bodies serializes");
        auto loaded = SceneSerializer::from_bytes(bytes.value());
        check(static_cast<bool>(loaded), "And deserializes");
        const Scene& copy = loaded.value();
        const auto ids = copy.entities();
        const auto crate = copy.find(ids[0])->rigid_body;
        check(crate && !crate->is_static && crate->mass == 4.5F && crate->restitution == 0.3F && crate->friction == 0.7F,
              "A dynamic body keeps mass, restitution and friction exactly");
        check(copy.find(ids[1])->rigid_body && copy.find(ids[1])->rigid_body->is_static, "A static body stays static");
        auto again = SceneSerializer::to_bytes(copy);
        check(again && again.value() == bytes.value(), "Save-load-save is still byte-identical");
        (void)a; (void)b;

        // A hostile file with an invalid rigid body must be refused by the engine's own validation.
        const auto forged = [](float mass, float restitution) {
            io::ByteWriter w;
            w.string("Forged"); w.u32(1); w.string("E");
            for (float v : {0.F, 0.F, 0.F, 0.F, 0.F, 0.F, 1.F, 1.F, 1.F, 1.F}) w.f32(v);
            w.u8(8); w.u32(0);
            w.u8(0); w.f32(mass); w.f32(restitution); w.f32(0.5F);
            const io::Magic magic{{'A', '3', 'D', 'S', 'C', 'N', '0', '1'}};
            return SceneSerializer::from_bytes(io::wrap_envelope(magic, 1, w.bytes, 1U << 20).value());
        };
        check(static_cast<bool>(forged(1.0F, 0.5F)), "A well-formed forged rigid body is accepted (control)");
        check(!forged(-3.0F, 0.5F), "A file with a negative mass is rejected");
        check(!forged(1.0F, 9.0F), "A file with restitution 9 is rejected");
    }
    {   // A cube falls onto the ground and stops
        Scene scene("S");
        const EntityId ground = add_ground(scene);
        const EntityId cube = add_cube(scene, "Cube", {0, 3, 0}, {1, 1, 1}, dynamic_body());
        const Transform ground_before = scene.find(ground)->transform;
        SceneSimulation sim(scene, cube_bounds());
        check(static_cast<bool>(sim.start()) && sim.running() && sim.simulated_count() == 2, "Start simulates both bodies");
        advance_seconds(sim, 3.0F);
        const Transform t = scene.find(cube)->transform;
        check(near(t.position.y, 0.75F, 0.03F), "The cube comes to rest on top of the ground (0.25 + 0.5)");
        check(near(t.position.x, 0.0F, 0.02F) && near(t.position.z, 0.0F, 0.02F), "It lands without drifting");
        check(std::fabs(t.rotation.x) < 0.01F && std::fabs(t.rotation.z) < 0.01F, "It stays level");
        check(std::memcmp(&ground_before, &scene.find(ground)->transform, sizeof(Transform)) == 0, "A static body is never written back");
        check(t.scale.x == 1.0F && t.scale.y == 1.0F, "Scale is never touched by the simulation");
    }
    {   // The collider follows the entity scale
        Scene scene("S");
        (void)add_ground(scene);
        const EntityId tall = add_cube(scene, "Tall", {0, 4, 0}, {1, 2, 1}, dynamic_body());
        SceneSimulation sim(scene, cube_bounds());
        (void)sim.start();
        advance_seconds(sim, 3.0F);
        check(near(scene.find(tall)->transform.position.y, 0.25F + 1.0F, 0.03F), "A cube scaled 2x in Y rests with its center 1.0 above the ground top");
    }
    {   // Stack
        Scene scene("S");
        (void)add_ground(scene);
        const EntityId low = add_cube(scene, "Low", {0, 1.0F, 0}, {1, 1, 1}, dynamic_body());
        const EntityId high = add_cube(scene, "High", {0, 2.2F, 0}, {1, 1, 1}, dynamic_body());
        SceneSimulation sim(scene, cube_bounds());
        (void)sim.start();
        advance_seconds(sim, 4.0F);
        check(near(scene.find(low)->transform.position.y, 0.75F, 0.04F) && near(scene.find(high)->transform.position.y, 1.75F, 0.06F),
              "Two dynamic cubes stack on the ground");
    }
    {   // A tilted cube settles flat and the rotation is written back
        Scene scene("S");
        (void)add_ground(scene);
        const EntityId cube = add_cube(scene, "Cube", {0, 2, 0}, {1, 1, 1}, dynamic_body());
        scene.find(cube)->transform.rotation = Quaternion::from_euler_xyz({0.6F, 0.0F, 0.5F});
        const Quaternion start = scene.find(cube)->transform.rotation;
        SceneSimulation sim(scene, cube_bounds());
        (void)sim.start();
        advance_seconds(sim, 0.35F);
        const Quaternion falling = scene.find(cube)->transform.rotation;
        check(std::memcmp(&falling, &start, sizeof(Quaternion)) == 0, "In free fall the rotation does not change");
        advance_seconds(sim, 0.35F);
        const Quaternion landed = scene.find(cube)->transform.rotation;
        check(std::fabs(landed.x - start.x) > 1.0e-3F || std::fabs(landed.z - start.z) > 1.0e-3F, "After the impact the rotation is written back as the cube tumbles");
        advance_seconds(sim, 4.0F);
        check(near(scene.find(cube)->transform.position.y, 0.75F, 0.06F), "A tilted cube ends lying flat on the ground");
    }
    {   // stop() restores everything exactly
        Scene scene("S");
        (void)add_ground(scene);
        const EntityId cube = add_cube(scene, "Cube", {0.5F, 3, 0.25F}, {1, 1, 1}, dynamic_body());
        scene.find(cube)->transform.rotation = Quaternion::from_euler_xyz({0.2F, 0.4F, 0.1F});
        const Bytes before = state_of(scene);
        SceneSimulation sim(scene, cube_bounds());
        (void)sim.start();
        advance_seconds(sim, 2.0F);
        check(state_of(scene) != before, "The scene changed while playing");
        sim.stop();
        check(!sim.running() && state_of(scene) == before, "stop() restores every transform bit for bit");
        sim.stop();
        check(!sim.running() && state_of(scene) == before, "stop() twice is harmless");
        check(static_cast<bool>(sim.start()) && sim.running(), "The simulation can be started again after stopping");
    }
    {   // Misuse
        Scene scene("S");
        (void)add_ground(scene);
        SceneSimulation sim(scene, cube_bounds());
        check(!sim.advance(0.016F), "Advancing before start is an error");
        (void)sim.start();
        check(!sim.start(), "Starting twice is an error");
        const auto none = sim.advance(0.001F);
        check(none && none.value() == 0, "A frame shorter than a step takes no step");
        const auto one = sim.advance(0.016F);
        check(one && one.value() == 1, "Accumulated time becomes a step");
        SceneSimulation no_bounds(scene, nullptr);
        check(!no_bounds.start(), "Without a mesh bounds provider it cannot start");
    }
    {   // Entities that cannot be simulated are skipped and counted
        Scene scene("S");
        (void)add_ground(scene);
        const EntityId parent = add_cube(scene, "Parent", {0, 5, 0}, {1, 1, 1}, std::nullopt);
        const EntityId child = add_cube(scene, "Child", {0, 0, 0}, {1, 1, 1}, dynamic_body());
        (void)scene.set_parent(child, parent);
        const EntityId unknown = scene.create_entity("UnknownMesh");
        (void)scene.set_mesh_renderer(unknown, {77, 0, true});
        (void)scene.set_rigid_body(unknown, dynamic_body());
        (void)add_cube(scene, "Flat", {0, 5, 0}, {1, 0.0F, 1}, dynamic_body());
        const EntityId no_body = add_cube(scene, "NoBody", {3, 5, 0}, {1, 1, 1}, std::nullopt);
        const EntityId no_mesh = scene.create_entity("NoMesh");
        (void)scene.set_rigid_body(no_mesh, dynamic_body());
        SceneSimulation sim(scene, cube_bounds());
        (void)sim.start();
        check(sim.simulated_count() == 1, "Only the ground is simulated");
        check(sim.skipped_count() == 3, "A parented body, an unknown mesh and a zero scale are skipped and counted");
        const Vec3 before = scene.find(child)->transform.position;
        advance_seconds(sim, 1.0F);
        check(scene.find(child)->transform.position.y == before.y, "A skipped entity is left alone");
        check(scene.find(no_body)->transform.position.y == 5.0F && scene.find(parent)->transform.position.y == 5.0F,
              "Entities without a rigid body are never moved");
    }
    {   // Determinism
        const auto simulate = []() {
            Scene scene("S");
            (void)add_ground(scene);
            for (int i = 0; i < 6; ++i)
                (void)add_cube(scene, "C", {0.3F * static_cast<float>(i), 1.5F + 1.3F * static_cast<float>(i), 0.1F * static_cast<float>(i)}, {1, 1, 1}, dynamic_body());
            SceneSimulation sim(scene, cube_bounds());
            (void)sim.start();
            advance_seconds(sim, 3.0F);
            return state_of(scene);
        };
        check(simulate() == simulate(), "Two identical simulations produce byte-identical scenes");
    }
    {   // Editor session: play mode and editing
        Scene scene("S");
        EditorSession session(scene, cube_bounds());
        NewEntityOptions ground_options;
        Transform ground_transform;
        ground_transform.scale = {10, 0.5F, 10};
        ground_options.transform = ground_transform;
        ground_options.rigid_body = static_body();
        const EntityId ground = session.add_mesh_entity("Ground", kCube, 0, ground_options).value();
        check(scene.find(ground)->rigid_body && scene.find(ground)->transform.scale.x == 10.0F, "add_mesh_entity applies the starting transform and rigid body");
        NewEntityOptions cube_options;
        Transform cube_transform;
        cube_transform.position = {0, 3, 0};
        cube_options.transform = cube_transform;
        cube_options.rigid_body = dynamic_body();
        const EntityId cube = session.add_mesh_entity("Cube", kCube, 0, cube_options).value();

        check(static_cast<bool>(session.undo()) && scene.find(cube) == nullptr, "Undo removes an entity that was created with options");
        check(static_cast<bool>(session.redo()) && scene.find(cube)->rigid_body && near(scene.find(cube)->transform.position.y, 3.0F, 1.0e-6F),
              "Redo restores it with its rigid body and position");

        const Bytes before = state_of(scene);
        check(static_cast<bool>(session.play()) && session.playing() && session.simulated_body_count() == 2, "play() starts the simulation");
        check(!session.add_mesh_entity("X", kCube) && !session.delete_selected() && !session.undo() && !session.redo(),
              "Add, delete, undo and redo are refused while playing");
        check(!session.set_transform(cube, Transform{}) && !session.set_rigid_body(cube, std::nullopt), "Direct edits are refused while playing");
        check(!session.play(), "play() while playing is an error");

        session.set_tool(EditorTool::Move);
        (void)session.select(cube);
        check(session.gizmo_draw_list(OrbitCamera().view_matrix()).empty(), "The gizmo is hidden while playing");

        for (int i = 0; i < 180; ++i) (void)session.simulate(1.0F / 60.0F);
        check(near(scene.find(cube)->transform.position.y, 0.75F, 0.04F), "The cube falls onto the ground during play");
        const OrbitCamera camera;
        const Mat4 view = camera.view_matrix();
        const Mat4 projection = camera.projection_matrix(16.0F / 9.0F).value();
        check(static_cast<bool>(session.pick(view, projection, 800, 450, 1600, 900)), "Picking still works while playing");

        session.stop();
        check(!session.playing() && state_of(scene) == before, "stop() brings the scene back exactly");
        check(static_cast<bool>(session.undo()) && scene.find(cube) == nullptr, "The undo history is intact after a play session");
        check(static_cast<bool>(session.redo()) && scene.find(cube) != nullptr, "And redo works too");
        check(session.simulate(0.016F) && session.simulate(0.016F).value() == 0, "simulate() when not playing does nothing");

        check(static_cast<bool>(session.set_rigid_body(cube, std::nullopt)) && !scene.find(cube)->rigid_body, "A rigid body can be removed as an undoable action");
        check(static_cast<bool>(session.undo()) && scene.find(cube)->rigid_body, "Undo puts the rigid body back");
        check(static_cast<bool>(session.set_rigid_body(cube, static_body())) && scene.find(cube)->rigid_body->is_static, "A rigid body can be changed");
        check(static_cast<bool>(session.undo()) && !scene.find(cube)->rigid_body->is_static, "Undo restores the previous rigid body");
    }
    return failures == 0 ? 0 : 1;
}
