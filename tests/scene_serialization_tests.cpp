#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include "a3d/serialization/binary_io.hpp"
#include "a3d/serialization/scene_serializer.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}

using Bytes = std::vector<std::uint8_t>;
const a3d::io::Magic kMagic{{'A', '3', 'D', 'S', 'C', 'N', '0', '1'}};

// Builds a file with a valid envelope around an arbitrary payload, to test staging validation.
Bytes envelope(const Bytes& payload) {
    return a3d::io::wrap_envelope(kMagic, 1, payload, 1U << 20).value();
}

Bytes forged_payload(std::uint32_t count, const std::vector<std::vector<std::uint32_t>>& children) {
    a3d::io::ByteWriter w;
    w.string("Forged");
    w.u32(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        w.string("E");
        for (float v : {0.F, 0.F, 0.F, 0.F, 0.F, 0.F, 1.F, 1.F, 1.F, 1.F}) w.f32(v);
        w.u8(0);
        const auto& list = i < children.size() ? children[i] : std::vector<std::uint32_t>{};
        w.u32(static_cast<std::uint32_t>(list.size()));
        for (std::uint32_t c : list) w.u32(c);
    }
    return w.bytes;
}

a3d::Scene build_scene(a3d::EntityId& root, a3d::EntityId& child_a, a3d::EntityId& child_b) {
    a3d::Scene scene("Sample");
    root = scene.create_entity("Root");
    child_a = scene.create_entity("ChildA");
    child_b = scene.create_entity("ChildB");
    a3d::Transform t;
    t.position = {1.5F, -2.0F, 3.25F};
    t.rotation = a3d::Quaternion::from_euler_xyz({0.3F, 1.1F, -0.7F});
    t.scale = {1.0F, 2.0F, 0.5F};
    (void)scene.set_local_transform(child_a, t);
    (void)scene.set_parent(child_b, root);   // B is attached first, then A: order must survive.
    (void)scene.set_parent(child_a, root);
    (void)scene.set_mesh_renderer(child_a, {42, 7, false});
    (void)scene.set_camera(root, {45.0F, 0.1F, 500.0F, true});
    (void)scene.set_light(child_b, {a3d::LightType::Spot, {0.5F, 0.25F, 1.0F}, 3.0F, 25.0F});
    return scene;
}
} // namespace

int main() {
    a3d::EntityId root, a, b;
    const a3d::Scene scene = build_scene(root, a, b);
    const auto first = a3d::SceneSerializer::to_bytes(scene);
    check(static_cast<bool>(first), "Serialize a scene with hierarchy and components");
    if (!first) return 1;

    const auto loaded = a3d::SceneSerializer::from_bytes(first.value());
    check(static_cast<bool>(loaded), "Deserialize the scene");
    if (!loaded) return 1;
    const a3d::Scene& copy = loaded.value();
    check(copy.name() == "Sample" && copy.entity_count() == 3, "Restore scene name and entity count");

    const auto ids = copy.entities();
    const a3d::EntityData* r = copy.find(ids[0]);
    const a3d::EntityData* ca = copy.find(ids[1]);
    const a3d::EntityData* cb = copy.find(ids[2]);
    check(r->name == "Root" && ca->name == "ChildA" && cb->name == "ChildB", "Restore entity names");
    check(r->children.size() == 2 && r->children[0] == ids[2] && r->children[1] == ids[1],
          "Preserve child order (B before A)");
    check(ca->parent == ids[0] && cb->parent == ids[0] && !r->parent.valid(), "Restore parent links");
    check(ca->transform.position.y == -2.0F && ca->transform.scale.z == 0.5F, "Restore transform exactly");
    check(ca->mesh_renderer && ca->mesh_renderer->mesh_asset == 42 && !ca->mesh_renderer->visible,
          "Restore mesh renderer");
    check(r->camera && r->camera->primary && r->camera->far_clip == 500.0F, "Restore camera");
    check(cb->light && cb->light->type == a3d::LightType::Spot && cb->light->range == 25.0F, "Restore light");

    const auto world_original = scene.world_matrix(a);
    const auto world_copy = copy.world_matrix(ids[1]);
    bool same_world = world_original && world_copy;
    if (same_world)
        for (int i = 0; i < 16; ++i)
            same_world = same_world && world_original.value().values[static_cast<std::size_t>(i)] == world_copy.value().values[static_cast<std::size_t>(i)];
    check(same_world, "World matrices match after round-trip");

    const auto second = a3d::SceneSerializer::to_bytes(copy);
    check(second && second.value() == first.value(), "Save-load-save is byte-identical (deterministic)");

    // Handles with holes: destroyed entities must not leak into the file.
    a3d::Scene sparse("Sparse");
    const auto s1 = sparse.create_entity("One");
    const auto s2 = sparse.create_entity("Two");
    const auto s3 = sparse.create_entity("Three");
    (void)sparse.set_parent(s3, s2);
    (void)sparse.destroy_entity(s1);
    const auto sparse_bytes = a3d::SceneSerializer::to_bytes(sparse);
    const auto sparse_loaded = sparse_bytes ? a3d::SceneSerializer::from_bytes(sparse_bytes.value())
                                            : a3d::Result<a3d::Scene>::failure(a3d::ErrorCode::InternalError, "x");
    check(sparse_loaded && sparse_loaded.value().entity_count() == 2, "Scene with destroyed entity round-trips");
    if (sparse_loaded) {
        const auto sids = sparse_loaded.value().entities();
        check(sparse_loaded.value().find(sids[1])->parent == sids[0], "Hierarchy survives index compaction");
    }

    check(static_cast<bool>(a3d::SceneSerializer::to_bytes(a3d::Scene("Empty"))), "Serialize an empty scene");
    const auto too_long = a3d::SceneSerializer::to_bytes(a3d::Scene(std::string(5000, 'x')));
    check(!too_long && too_long.error().code == a3d::ErrorCode::InvalidArgument,
          "Refuse to write a name the loader would reject");

    // Corruption and malformed input must fail with an error and never crash.
    Bytes corrupted = first.value();
    corrupted.back() = static_cast<std::uint8_t>(corrupted.back() ^ 0x5A);
    check(!a3d::SceneSerializer::from_bytes(corrupted), "Reject corrupted payload (checksum)");
    Bytes bad_magic = first.value();
    bad_magic[0] = 'X';
    check(!a3d::SceneSerializer::from_bytes(bad_magic), "Reject wrong magic");
    Bytes truncated(first.value().begin(), first.value().begin() + 20);
    check(!a3d::SceneSerializer::from_bytes(truncated), "Reject truncated file");
    check(!a3d::SceneSerializer::from_bytes({}), "Reject empty input");

    // Valid envelope, hostile content: staging validation must catch it.
    check(static_cast<bool>(a3d::SceneSerializer::from_bytes(envelope(forged_payload(2, {{1}})))),
          "Accept a well-formed forged file (control)");
    check(!a3d::SceneSerializer::from_bytes(envelope(forged_payload(2, {{1}, {0}}))),
          "Reject hierarchy cycle");
    check(!a3d::SceneSerializer::from_bytes(envelope(forged_payload(1, {{0}}))), "Reject self-parenting");
    check(!a3d::SceneSerializer::from_bytes(envelope(forged_payload(2, {{5}}))), "Reject out-of-range child index");
    check(!a3d::SceneSerializer::from_bytes(envelope(forged_payload(3, {{2}, {2}}))), "Reject entity with two parents");
    {   // Header only: huge counts must be rejected before any per-entity allocation.
        a3d::io::ByteWriter w;
        w.string("Huge"); w.u32(0x7FFFFFFFU);
        check(!a3d::SceneSerializer::from_bytes(envelope(w.bytes)), "Reject entity count above the limit");
        a3d::io::ByteWriter within_limit;
        within_limit.string("Short"); within_limit.u32(900000U);
        check(!a3d::SceneSerializer::from_bytes(envelope(within_limit.bytes)),
              "Reject entity count the payload cannot contain");
    }
    Bytes trailing = forged_payload(1, {});
    trailing.push_back(0);
    check(!a3d::SceneSerializer::from_bytes(envelope(trailing)), "Reject trailing bytes");

    {   // NaN position
        a3d::io::ByteWriter w;
        w.string("Nan"); w.u32(1); w.string("E");
        for (float v : {std::numeric_limits<float>::quiet_NaN(), 0.F, 0.F, 0.F, 0.F, 0.F, 1.F, 1.F, 1.F, 1.F}) w.f32(v);
        w.u8(0); w.u32(0);
        check(!a3d::SceneSerializer::from_bytes(envelope(w.bytes)), "Reject NaN transform");
    }
    {   // Non-normalized rotation
        a3d::io::ByteWriter w;
        w.string("Rot"); w.u32(1); w.string("E");
        for (float v : {0.F, 0.F, 0.F, 0.F, 0.F, 0.F, 5.F, 1.F, 1.F, 1.F}) w.f32(v);
        w.u8(0); w.u32(0);
        check(!a3d::SceneSerializer::from_bytes(envelope(w.bytes)), "Reject non-normalized rotation");
    }
    {   // Invalid camera (near > far) must be caught by the engine's own setter.
        a3d::io::ByteWriter w;
        w.string("Cam"); w.u32(1); w.string("E");
        for (float v : {0.F, 0.F, 0.F, 0.F, 0.F, 0.F, 1.F, 1.F, 1.F, 1.F}) w.f32(v);
        w.u8(2); w.u32(0);
        w.f32(60.F); w.f32(10.F); w.f32(1.F); w.u8(0);
        check(!a3d::SceneSerializer::from_bytes(envelope(w.bytes)), "Reject camera with invalid projection");
    }
    {   // Unknown component flag
        a3d::io::ByteWriter w;
        w.string("Flag"); w.u32(1); w.string("E");
        for (float v : {0.F, 0.F, 0.F, 0.F, 0.F, 0.F, 1.F, 1.F, 1.F, 1.F}) w.f32(v);
        w.u8(0x80); w.u32(0);
        check(!a3d::SceneSerializer::from_bytes(envelope(w.bytes)), "Reject unknown component flags");
    }

    // File round-trip, atomic replace, and missing file.
    const auto path = (std::filesystem::temp_directory_path() / "a3d-scene-test" / "Main.scene.a3d").string();
    check(static_cast<bool>(a3d::SceneSerializer::save(path, scene)), "Save scene to file");
    check(static_cast<bool>(a3d::SceneSerializer::save(path, scene)), "Overwrite existing scene file");
    check(!std::filesystem::exists(path + ".tmp"), "No temporary file left behind");
    const auto from_file = a3d::SceneSerializer::load(path);
    check(from_file && from_file.value().entity_count() == 3, "Load scene from file");
    const auto missing = a3d::SceneSerializer::load(path + ".missing");
    check(!missing && missing.error().code == a3d::ErrorCode::NotFound, "Missing file returns NotFound");
    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(path).parent_path(), ec);

    return failures == 0 ? 0 : 1;
}
