#include "a3d/serialization/scene_serializer.hpp"

#include <cmath>
#include <optional>
#include <unordered_map>
#include <utility>
#include "a3d/serialization/binary_io.hpp"

namespace a3d {
namespace {
const io::Magic kSceneMagic{{'A', '3', 'D', 'S', 'C', 'N', '0', '1'}};
constexpr std::uint8_t kHasMesh = 1U << 0, kHasCamera = 1U << 1, kHasLight = 1U << 2, kHasRigidBody = 1U << 3;
constexpr std::uint8_t kKnownFlags = kHasMesh | kHasCamera | kHasLight | kHasRigidBody;
// Stored rotations come from Scene::set_local_transform, which normalizes them.
constexpr float kMinimumRotationLength = 0.99F, kMaximumRotationLength = 1.01F;

template <typename T>
Result<T> invalid(const char* message) { return Result<T>::failure(ErrorCode::InvalidArgument, message); }

struct Record {
    std::string name;
    Transform transform;
    std::optional<MeshRendererComponent> mesh;
    std::optional<CameraComponent> camera;
    std::optional<LightComponent> light;
    std::optional<RigidBodyComponent> rigid_body;
    std::vector<std::uint32_t> children;
};

void write_vec3(io::ByteWriter& w, const Vec3& v) { w.f32(v.x); w.f32(v.y); w.f32(v.z); }
bool read_vec3(io::ByteReader& r, Vec3& v) { return r.f32(v.x) && r.f32(v.y) && r.f32(v.z); }

bool read_record(io::ByteReader& r, Record& rec, std::uint32_t entity_count) {
    std::uint8_t flags = 0;
    std::uint32_t child_count = 0;
    if (!r.string(rec.name) || !read_vec3(r, rec.transform.position) ||
        !r.f32(rec.transform.rotation.x) || !r.f32(rec.transform.rotation.y) ||
        !r.f32(rec.transform.rotation.z) || !r.f32(rec.transform.rotation.w) ||
        !read_vec3(r, rec.transform.scale) || !r.u8(flags) || !r.u32(child_count))
        return false;
    if ((flags & ~kKnownFlags) != 0 || child_count > entity_count) return false;
    // Each child index needs 4 bytes: reject counts the remaining data cannot satisfy.
    if (static_cast<std::uint64_t>(child_count) * 4ULL > r.remaining()) return false;
    rec.children.reserve(child_count);
    for (std::uint32_t i = 0; i < child_count; ++i) {
        std::uint32_t child = 0;
        if (!r.u32(child)) return false;
        rec.children.push_back(child);
    }
    if ((flags & kHasMesh) != 0) {
        MeshRendererComponent mesh;
        std::uint8_t visible = 0;
        if (!r.u64(mesh.mesh_asset) || !r.u64(mesh.material_asset) || !r.u8(visible) || visible > 1) return false;
        mesh.visible = visible == 1;
        rec.mesh = mesh;
    }
    if ((flags & kHasCamera) != 0) {
        CameraComponent camera;
        std::uint8_t primary = 0;
        if (!r.f32(camera.vertical_fov_degrees) || !r.f32(camera.near_clip) || !r.f32(camera.far_clip) ||
            !r.u8(primary) || primary > 1)
            return false;
        camera.primary = primary == 1;
        rec.camera = camera;
    }
    if ((flags & kHasLight) != 0) {
        LightComponent light;
        std::uint8_t type = 0;
        if (!r.u8(type) || type > static_cast<std::uint8_t>(LightType::Spot) || !read_vec3(r, light.color) ||
            !r.f32(light.intensity) || !r.f32(light.range))
            return false;
        light.type = static_cast<LightType>(type);
        rec.light = light;
    }
    if ((flags & kHasRigidBody) != 0) {
        RigidBodyComponent body;
        std::uint8_t is_static = 0;
        if (!r.u8(is_static) || is_static > 1 || !r.f32(body.mass) || !r.f32(body.restitution) || !r.f32(body.friction))
            return false;
        body.is_static = is_static == 1;
        rec.rigid_body = body;
    }
    return true;
}
} // namespace

Result<std::vector<std::uint8_t>> SceneSerializer::to_bytes(const Scene& scene) {
    using R = Result<std::vector<std::uint8_t>>;
    const std::vector<EntityId> ids = scene.entities();
    if (ids.size() > maximum_entities)
        return R::failure(ErrorCode::CapacityExceeded, "Scene has more entities than the format supports");
    std::unordered_map<std::uint32_t, std::uint32_t> saved_index;
    saved_index.reserve(ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) saved_index[ids[i].index] = static_cast<std::uint32_t>(i);

    io::ByteWriter w;
    if (!w.string(scene.name())) return R::failure(ErrorCode::InvalidArgument, "Scene name is too long to serialize");
    w.u32(static_cast<std::uint32_t>(ids.size()));
    for (const EntityId id : ids) {
        const EntityData* data = scene.find(id);
        if (data == nullptr) return R::failure(ErrorCode::InternalError, "Scene reported an entity that cannot be resolved");
        if (!w.string(data->name)) return R::failure(ErrorCode::InvalidArgument, "Entity name is too long to serialize");
        write_vec3(w, data->transform.position);
        w.f32(data->transform.rotation.x); w.f32(data->transform.rotation.y);
        w.f32(data->transform.rotation.z); w.f32(data->transform.rotation.w);
        write_vec3(w, data->transform.scale);
        std::uint8_t flags = 0;
        if (data->mesh_renderer) flags = static_cast<std::uint8_t>(flags | kHasMesh);
        if (data->camera) flags = static_cast<std::uint8_t>(flags | kHasCamera);
        if (data->light) flags = static_cast<std::uint8_t>(flags | kHasLight);
        if (data->rigid_body) flags = static_cast<std::uint8_t>(flags | kHasRigidBody);
        w.u8(flags);
        w.u32(static_cast<std::uint32_t>(data->children.size()));
        for (const EntityId child : data->children) {
            const auto found = saved_index.find(child.index);
            if (found == saved_index.end() || scene.find(child) == nullptr)
                return R::failure(ErrorCode::InternalError, "Scene hierarchy references an entity that does not exist");
            w.u32(found->second);
        }
        if (data->mesh_renderer) {
            w.u64(data->mesh_renderer->mesh_asset); w.u64(data->mesh_renderer->material_asset);
            w.u8(data->mesh_renderer->visible ? 1U : 0U);
        }
        if (data->camera) {
            w.f32(data->camera->vertical_fov_degrees); w.f32(data->camera->near_clip);
            w.f32(data->camera->far_clip); w.u8(data->camera->primary ? 1U : 0U);
        }
        if (data->light) {
            w.u8(static_cast<std::uint8_t>(data->light->type)); write_vec3(w, data->light->color);
            w.f32(data->light->intensity); w.f32(data->light->range);
        }
        if (data->rigid_body) {
            w.u8(data->rigid_body->is_static ? 1U : 0U); w.f32(data->rigid_body->mass);
            w.f32(data->rigid_body->restitution); w.f32(data->rigid_body->friction);
        }
    }
    return io::wrap_envelope(kSceneMagic, format_version, w.bytes, maximum_payload_bytes);
}

Result<Scene> SceneSerializer::from_bytes(const std::vector<std::uint8_t>& bytes) {
    auto unwrapped = io::unwrap_envelope(bytes, kSceneMagic, format_version);
    if (!unwrapped) return Result<Scene>::failure(unwrapped.error().code, unwrapped.error().message);
    const std::vector<std::uint8_t> payload = unwrapped.take_value();

    // Stage 1: parse and validate into temporary records. The caller's scene is never touched.
    io::ByteReader r(payload);
    std::string scene_name;
    std::uint32_t entity_count = 0;
    if (!r.string(scene_name) || !r.u32(entity_count)) return invalid<Scene>("Scene header is malformed");
    if (entity_count > maximum_entities) return invalid<Scene>("Scene entity count exceeds the supported limit");
    // Smallest possible record: name length (4) + transform (10 floats) + flags (1) + child count (4).
    constexpr std::uint64_t kMinimumRecordBytes = 4 + 40 + 1 + 4;
    if (static_cast<std::uint64_t>(entity_count) * kMinimumRecordBytes > r.remaining())
        return invalid<Scene>("Scene entity count exceeds what the payload can contain");
    std::vector<Record> records(entity_count);
    std::vector<bool> has_parent(entity_count, false);
    for (std::uint32_t i = 0; i < entity_count; ++i) {
        if (!read_record(r, records[i], entity_count)) return invalid<Scene>("Entity record is malformed");
        const Transform& t = records[i].transform;
        const float length = std::sqrt(t.rotation.length_squared());
        if (!t.is_valid() || !(length >= kMinimumRotationLength && length <= kMaximumRotationLength))
            return invalid<Scene>("Entity transform is not finite or its rotation is not normalized");
        for (const std::uint32_t child : records[i].children) {
            if (child >= entity_count || child == i) return invalid<Scene>("Entity child reference is invalid");
            if (has_parent[child]) return invalid<Scene>("Entity has more than one parent");
            has_parent[child] = true;
        }
    }
    if (!r.finished()) return invalid<Scene>("Scene payload contains unexpected trailing data");

    // Stage 2: build. Component setters re-run the engine's own validation.
    Scene scene(std::move(scene_name));
    std::vector<EntityId> ids;
    ids.reserve(entity_count);
    for (const Record& rec : records) {
        const EntityId id = scene.create_entity(rec.name);
        if (!id.valid()) return Result<Scene>::failure(ErrorCode::CapacityExceeded, "Could not allocate scene entity");
        scene.find(id)->transform = rec.transform;  // validated above; keeps stored bits exactly
        if (rec.mesh) { const auto ok = scene.set_mesh_renderer(id, *rec.mesh); if (!ok) return Result<Scene>::failure(ok.error().code, ok.error().message); }
        if (rec.camera) { const auto ok = scene.set_camera(id, *rec.camera); if (!ok) return Result<Scene>::failure(ok.error().code, ok.error().message); }
        if (rec.light) { const auto ok = scene.set_light(id, *rec.light); if (!ok) return Result<Scene>::failure(ok.error().code, ok.error().message); }
        if (rec.rigid_body) { const auto ok = scene.set_rigid_body(id, rec.rigid_body); if (!ok) return Result<Scene>::failure(ok.error().code, ok.error().message); }
        ids.push_back(id);
    }
    for (std::uint32_t i = 0; i < entity_count; ++i) {
        for (const std::uint32_t child : records[i].children) {
            const auto ok = scene.set_parent(ids[child], ids[i]);  // rejects cycles
            if (!ok) return Result<Scene>::failure(ok.error().code, ok.error().message);
        }
    }
    return Result<Scene>::success(std::move(scene));
}

Result<void> SceneSerializer::save(const std::string& file_path, const Scene& scene) {
    const auto bytes = to_bytes(scene);
    if (!bytes) return Result<void>::failure(bytes.error().code, bytes.error().message);
    return io::write_file_atomic(file_path, bytes.value());
}

Result<Scene> SceneSerializer::load(const std::string& file_path) {
    constexpr std::uint64_t limit = maximum_payload_bytes + io::kEnvelopeHeaderSize;
    auto bytes = io::read_file_limited(file_path, limit);
    if (!bytes) return Result<Scene>::failure(bytes.error().code, bytes.error().message);
    return from_bytes(bytes.value());
}

} // namespace a3d
