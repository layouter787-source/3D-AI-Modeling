#include "a3d/physics/physics_world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace a3d::physics {
namespace {
constexpr float kEpsilon = 1.0e-6F;

struct BoxAxes {
    std::array<Vec3, 3> axis;
};

BoxAxes axes_of(const Quaternion& rotation) {
    return {{rotation.rotate({1, 0, 0}), rotation.rotate({0, 1, 0}), rotation.rotate({0, 0, 1})}};
}

float component(const Vec3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }

std::array<Vec3, 8> box_vertices(const Vec3& center, const BoxAxes& axes, const Vec3& half) {
    std::array<Vec3, 8> vertices{};
    for (int i = 0; i < 8; ++i) {
        const float sx = (i & 1) != 0 ? 1.0F : -1.0F;
        const float sy = (i & 2) != 0 ? 1.0F : -1.0F;
        const float sz = (i & 4) != 0 ? 1.0F : -1.0F;
        vertices[static_cast<std::size_t>(i)] =
            center + axes.axis[0] * (sx * half.x) + axes.axis[1] * (sy * half.y) + axes.axis[2] * (sz * half.z);
    }
    return vertices;
}

bool valid_positive(float value) { return std::isfinite(value) && value > 0.0F; }

Vec3 perpendicular_to(const Vec3& n) {
    const Vec3 helper = std::fabs(n.x) < 0.9F ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
    return n.cross(helper).normalized();
}

struct Aabb3 {
    Vec3 minimum, maximum;
};

Vec3 apply_inverse_inertia(const Quaternion& rotation, const Vec3& inverse_local, const Vec3& v) {
    const Vec3 local = rotation.conjugate().rotate(v);
    return rotation.rotate({local.x * inverse_local.x, local.y * inverse_local.y, local.z * inverse_local.z});
}
} // namespace

PhysicsWorld::PhysicsWorld(const WorldSettings& settings) : settings_(settings) {
    if (!valid_positive(settings_.fixed_step)) settings_.fixed_step = 1.0F / 60.0F;
    settings_.max_steps_per_update = std::max(1, settings_.max_steps_per_update);
    settings_.solver_iterations = std::max(1, settings_.solver_iterations);
}

BodyId PhysicsWorld::id_of(std::size_t index) const noexcept {
    return {static_cast<std::uint32_t>(index), bodies_[index].generation};
}

PhysicsWorld::Body* PhysicsWorld::find(BodyId body) noexcept {
    if (!body.valid() || body.index >= bodies_.size()) return nullptr;
    Body& b = bodies_[body.index];
    return b.alive && b.generation == body.generation ? &b : nullptr;
}

const PhysicsWorld::Body* PhysicsWorld::find(BodyId body) const noexcept {
    if (!body.valid() || body.index >= bodies_.size()) return nullptr;
    const Body& b = bodies_[body.index];
    return b.alive && b.generation == body.generation ? &b : nullptr;
}

bool PhysicsWorld::exists(BodyId body) const noexcept { return find(body) != nullptr; }

Result<BodyId> PhysicsWorld::create_body(const BodyDesc& desc) {
    using R = Result<BodyId>;
    if (alive_count_ >= settings_.max_bodies)
        return R::failure(ErrorCode::CapacityExceeded, "The physics world is full");
    if (!desc.position.is_finite() || !desc.rotation.is_finite() || !desc.linear_velocity.is_finite() ||
        !desc.angular_velocity.is_finite() || !std::isfinite(desc.mass) || !std::isfinite(desc.restitution) ||
        !std::isfinite(desc.friction) || !std::isfinite(desc.linear_damping) || !std::isfinite(desc.angular_damping))
        return R::failure(ErrorCode::InvalidArgument, "Body values must be finite");
    if (desc.restitution < 0.0F || desc.restitution > 1.0F || desc.friction < 0.0F ||
        desc.linear_damping < 0.0F || desc.angular_damping < 0.0F)
        return R::failure(ErrorCode::InvalidArgument, "Restitution must be in [0, 1]; friction and damping must not be negative");

    Body body;
    body.shape = desc.shape;
    const bool is_static = desc.mass <= 0.0F;
    switch (desc.shape.type) {
        case ShapeType::Sphere:
            if (!valid_positive(desc.shape.radius)) return R::failure(ErrorCode::InvalidArgument, "Sphere radius must be positive");
            break;
        case ShapeType::Box:
            if (!desc.shape.half_extents.is_finite() || desc.shape.half_extents.x <= 0.0F ||
                desc.shape.half_extents.y <= 0.0F || desc.shape.half_extents.z <= 0.0F)
                return R::failure(ErrorCode::InvalidArgument, "Box half extents must be positive");
            break;
        case ShapeType::Plane: {
            if (!is_static) return R::failure(ErrorCode::InvalidArgument, "A plane must be static");
            if (!desc.shape.normal.is_finite() || !std::isfinite(desc.shape.offset))
                return R::failure(ErrorCode::InvalidArgument, "Plane values must be finite");
            const Vec3 unit = desc.shape.normal.normalized();
            if (unit.length_squared() == 0.0F) return R::failure(ErrorCode::InvalidArgument, "Plane normal must not be zero");
            body.shape.normal = unit;
            break;
        }
    }
    body.position = desc.position;
    body.rotation = desc.rotation.normalized();
    body.linear_velocity = is_static ? Vec3{0, 0, 0} : desc.linear_velocity;
    body.angular_velocity = is_static ? Vec3{0, 0, 0} : desc.angular_velocity;
    body.restitution = desc.restitution;
    body.friction = desc.friction;
    body.linear_damping = desc.linear_damping;
    body.angular_damping = desc.angular_damping;
    if (!is_static) {
        body.inverse_mass = 1.0F / desc.mass;
        if (desc.shape.type == ShapeType::Sphere) {
            const float inertia = 0.4F * desc.mass * desc.shape.radius * desc.shape.radius;
            body.inverse_inertia_local = {1.0F / inertia, 1.0F / inertia, 1.0F / inertia};
        } else {
            const Vec3 h = desc.shape.half_extents;
            const float m3 = desc.mass / 3.0F;
            body.inverse_inertia_local = {1.0F / (m3 * (h.y * h.y + h.z * h.z)), 1.0F / (m3 * (h.x * h.x + h.z * h.z)),
                                          1.0F / (m3 * (h.x * h.x + h.y * h.y))};
        }
        if (!body.inverse_inertia_local.is_finite())
            return R::failure(ErrorCode::InvalidArgument, "Mass and shape produce an invalid inertia");
    }

    std::size_t index = 0;
    if (!free_indices_.empty()) {
        index = free_indices_.back();
        free_indices_.pop_back();
        body.generation = bodies_[index].generation;
        bodies_[index] = body;
    } else {
        index = bodies_.size();
        bodies_.push_back(body);
    }
    bodies_[index].alive = true;
    ++alive_count_;
    return R::success(id_of(index));
}

Result<void> PhysicsWorld::destroy_body(BodyId body) {
    Body* b = find(body);
    if (b == nullptr) return Result<void>::failure(ErrorCode::InvalidHandle, "Body handle is stale or invalid");
    b->alive = false;
    ++b->generation;
    if (b->generation == 0) b->generation = 1;
    free_indices_.push_back(body.index);
    --alive_count_;
    return Result<void>::success();
}

std::optional<BodyState> PhysicsWorld::state(BodyId body) const {
    const Body* b = find(body);
    if (b == nullptr) return std::nullopt;
    return BodyState{b->position, b->rotation, b->linear_velocity, b->angular_velocity, b->inverse_mass == 0.0F};
}

Result<void> PhysicsWorld::set_position(BodyId body, const Vec3& position) {
    Body* b = find(body);
    if (b == nullptr) return Result<void>::failure(ErrorCode::InvalidHandle, "Body handle is stale or invalid");
    if (!position.is_finite()) return Result<void>::failure(ErrorCode::InvalidArgument, "Position must be finite");
    b->position = position;
    return Result<void>::success();
}

Result<void> PhysicsWorld::set_linear_velocity(BodyId body, const Vec3& velocity) {
    Body* b = find(body);
    if (b == nullptr) return Result<void>::failure(ErrorCode::InvalidHandle, "Body handle is stale or invalid");
    if (!velocity.is_finite()) return Result<void>::failure(ErrorCode::InvalidArgument, "Velocity must be finite");
    if (b->inverse_mass != 0.0F) b->linear_velocity = velocity;
    return Result<void>::success();
}

Result<void> PhysicsWorld::apply_impulse(BodyId body, const Vec3& impulse, const Vec3& world_point) {
    Body* b = find(body);
    if (b == nullptr) return Result<void>::failure(ErrorCode::InvalidHandle, "Body handle is stale or invalid");
    if (!impulse.is_finite() || !world_point.is_finite())
        return Result<void>::failure(ErrorCode::InvalidArgument, "Impulse and point must be finite");
    if (b->inverse_mass == 0.0F) return Result<void>::success();
    b->linear_velocity = b->linear_velocity + impulse * b->inverse_mass;
    b->angular_velocity = b->angular_velocity +
        apply_inverse_inertia(b->rotation, b->inverse_inertia_local, (world_point - b->position).cross(impulse));
    return Result<void>::success();
}

// ---- Broadphase ------------------------------------------------------------------------------

namespace {
Aabb3 bounds_of(const Shape& shape, const Vec3& position, const Quaternion& rotation) {
    if (shape.type == ShapeType::Sphere) {
        const Vec3 r{shape.radius, shape.radius, shape.radius};
        return {position - r, position + r};
    }
    const BoxAxes axes = axes_of(rotation);
    Vec3 extent{0, 0, 0};
    for (int a = 0; a < 3; ++a) {
        const float h = component(shape.half_extents, a);
        const Vec3& axis = axes.axis[static_cast<std::size_t>(a)];
        extent = extent + Vec3{std::fabs(axis.x), std::fabs(axis.y), std::fabs(axis.z)} * h;
    }
    return {position - extent, position + extent};
}
} // namespace

std::vector<std::pair<std::size_t, std::size_t>> PhysicsWorld::find_pairs() const {
    struct Proxy {
        std::size_t index;
        Aabb3 box;
    };
    std::vector<Proxy> proxies;
    std::vector<std::size_t> planes;
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const Body& b = bodies_[i];
        if (!b.alive) continue;
        if (b.shape.type == ShapeType::Plane) planes.push_back(i);
        else proxies.push_back({i, bounds_of(b.shape, b.position, b.rotation)});
    }
    std::sort(proxies.begin(), proxies.end(), [](const Proxy& l, const Proxy& r) {
        return l.box.minimum.x < r.box.minimum.x || (l.box.minimum.x == r.box.minimum.x && l.index < r.index);
    });
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    for (std::size_t i = 0; i < proxies.size(); ++i) {
        for (std::size_t j = i + 1; j < proxies.size() && proxies[j].box.minimum.x <= proxies[i].box.maximum.x; ++j) {
            const Aabb3& p = proxies[i].box;
            const Aabb3& q = proxies[j].box;
            if (p.minimum.y > q.maximum.y || q.minimum.y > p.maximum.y) continue;
            if (p.minimum.z > q.maximum.z || q.minimum.z > p.maximum.z) continue;
            const std::size_t a = std::min(proxies[i].index, proxies[j].index);
            const std::size_t b = std::max(proxies[i].index, proxies[j].index);
            if (bodies_[a].inverse_mass == 0.0F && bodies_[b].inverse_mass == 0.0F) continue;  // Two static bodies never collide.
            pairs.emplace_back(a, b);
        }
    }
    for (const std::size_t plane : planes)
        for (const Proxy& proxy : proxies)
            if (bodies_[proxy.index].inverse_mass != 0.0F) pairs.emplace_back(plane, proxy.index);
    std::sort(pairs.begin(), pairs.end());  // Deterministic order regardless of the sweep order.
    return pairs;
}

std::vector<std::pair<BodyId, BodyId>> PhysicsWorld::broadphase_pairs() const {
    std::vector<std::pair<BodyId, BodyId>> result;
    for (const auto& pair : find_pairs()) result.emplace_back(id_of(pair.first), id_of(pair.second));
    return result;
}

// ---- Narrowphase -----------------------------------------------------------------------------

namespace {
struct RawContact {
    Vec3 point;
    Vec3 normal;
    float penetration;
    std::uint32_t feature;
};

// Normal points from a towards b in every function below.
void sphere_sphere(const Vec3& pa, float ra, const Vec3& pb, float rb, std::vector<RawContact>& out) {
    const Vec3 d = pb - pa;
    const float distance = d.length();
    const float sum = ra + rb;
    if (distance > sum) return;
    const Vec3 n = distance > kEpsilon ? d / distance : Vec3{0, 1, 0};
    const float penetration = sum - distance;
    out.push_back({pa + n * (ra - penetration * 0.5F), n, penetration, 0U});
}

void plane_sphere(const Shape& plane, const Vec3& center, float radius, std::vector<RawContact>& out) {
    const float distance = plane.normal.dot(center) - plane.offset;
    const float penetration = radius - distance;
    if (penetration <= 0.0F) return;
    out.push_back({center - plane.normal * distance, plane.normal, penetration, 0U});
}

void plane_box(const Shape& plane, const Vec3& center, const BoxAxes& axes, const Vec3& half, std::vector<RawContact>& out) {
    const std::array<Vec3, 8> vertices = box_vertices(center, axes, half);
    for (std::uint32_t i = 0; i < 8; ++i) {
        const Vec3& v = vertices[i];
        const float distance = plane.normal.dot(v) - plane.offset;
        if (distance < 0.0F) out.push_back({v - plane.normal * (distance * 0.5F), plane.normal, -distance, i});
    }
}

void box_sphere(const Vec3& box_center, const Quaternion& box_rotation, const Vec3& half, const Vec3& sphere_center,
                float radius, std::vector<RawContact>& out) {
    const Vec3 local = box_rotation.conjugate().rotate(sphere_center - box_center);
    const Vec3 closest{std::clamp(local.x, -half.x, half.x), std::clamp(local.y, -half.y, half.y),
                       std::clamp(local.z, -half.z, half.z)};
    const Vec3 delta = local - closest;
    const float distance_squared = delta.length_squared();
    if (distance_squared > radius * radius) return;
    if (distance_squared > kEpsilon * kEpsilon) {
        const float distance = std::sqrt(distance_squared);
        const Vec3 normal = box_rotation.rotate(delta / distance);
        out.push_back({box_center + box_rotation.rotate(closest), normal, radius - distance, 0U});
        return;
    }
    // The sphere center is inside the box: push out through the nearest face.
    int axis = 0;
    float best_depth = std::numeric_limits<float>::max();
    for (int a = 0; a < 3; ++a) {
        const float depth = component(half, a) - std::fabs(component(local, a));
        if (depth < best_depth) { best_depth = depth; axis = a; }
    }
    Vec3 local_normal{0, 0, 0};
    Vec3 surface = local;
    const float sign = component(local, axis) >= 0.0F ? 1.0F : -1.0F;
    if (axis == 0) { local_normal.x = sign; surface.x = sign * half.x; }
    else if (axis == 1) { local_normal.y = sign; surface.y = sign * half.y; }
    else { local_normal.z = sign; surface.z = sign * half.z; }
    out.push_back({box_center + box_rotation.rotate(surface), box_rotation.rotate(local_normal), radius + best_depth, 0U});
}

bool inside_box(const Vec3& point, const Vec3& center, const BoxAxes& axes, const Vec3& half, float tolerance) {
    const Vec3 d = point - center;
    for (int i = 0; i < 3; ++i)
        if (std::fabs(d.dot(axes.axis[static_cast<std::size_t>(i)])) > component(half, i) + tolerance) return false;
    return true;
}

void box_box(const Vec3& pa, const BoxAxes& A, const Vec3& ha, const Vec3& pb, const BoxAxes& B, const Vec3& hb,
             std::vector<RawContact>& out) {
    const Vec3 t = pb - pa;
    float best = std::numeric_limits<float>::max();
    Vec3 best_axis{0, 1, 0};
    int best_kind = 0;  // 0 = face of A, 1 = face of B, 2 = edge pair
    int best_i = 0, best_j = 0;

    const auto test_axis = [&](const Vec3& raw, int kind, int i, int j, bool prefer) -> bool {
        const float length = raw.length();
        if (length < 1.0e-5F) return true;  // Parallel edges: this axis carries no information.
        const Vec3 axis = raw / length;
        float ra = 0.0F, rb = 0.0F;
        for (int k = 0; k < 3; ++k) {
            ra += component(ha, k) * std::fabs(A.axis[static_cast<std::size_t>(k)].dot(axis));
            rb += component(hb, k) * std::fabs(B.axis[static_cast<std::size_t>(k)].dot(axis));
        }
        const float overlap = ra + rb - std::fabs(t.dot(axis));
        if (overlap < 0.0F) return false;  // Separating axis found.
        const float threshold = prefer ? best : best * 0.95F - 1.0e-4F;  // Edge axes must clearly beat face axes.
        if (overlap < threshold) {
            best = overlap;
            best_axis = t.dot(axis) >= 0.0F ? axis : -axis;
            best_kind = kind;
            best_i = i;
            best_j = j;
        }
        return true;
    };
    for (int i = 0; i < 3; ++i) if (!test_axis(A.axis[static_cast<std::size_t>(i)], 0, i, 0, true)) return;
    for (int i = 0; i < 3; ++i) if (!test_axis(B.axis[static_cast<std::size_t>(i)], 1, i, 0, true)) return;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (!test_axis(A.axis[static_cast<std::size_t>(i)].cross(B.axis[static_cast<std::size_t>(j)]), 2, i, j, false)) return;

    const Vec3 n = best_axis;
    if (best_kind == 2) {
        // Edge against edge: one contact at the midpoint of the closest points of the two edges.
        Vec3 point_a = pa, point_b = pb;
        for (int k = 0; k < 3; ++k) {
            if (k != best_i) {
                const float s = A.axis[static_cast<std::size_t>(k)].dot(n) > 0.0F ? 1.0F : -1.0F;
                point_a = point_a + A.axis[static_cast<std::size_t>(k)] * (s * component(ha, k));
            }
            if (k != best_j) {
                const float s = B.axis[static_cast<std::size_t>(k)].dot(n) > 0.0F ? -1.0F : 1.0F;
                point_b = point_b + B.axis[static_cast<std::size_t>(k)] * (s * component(hb, k));
            }
        }
        const Vec3 da = A.axis[static_cast<std::size_t>(best_i)];
        const Vec3 db = B.axis[static_cast<std::size_t>(best_j)];
        const Vec3 r = point_a - point_b;
        const float b_dot = da.dot(db);
        const float denominator = 1.0F - b_dot * b_dot;
        float s = 0.0F, u = 0.0F;
        if (denominator > 1.0e-6F) {
            const float d = da.dot(r), e = db.dot(r);
            s = (b_dot * e - d) / denominator;
            u = (e - b_dot * d) / denominator;
        }
        const Vec3 on_a = point_a + da * s;
        const Vec3 on_b = point_b + db * u;
        out.push_back({(on_a + on_b) * 0.5F, n, best,
                       (2U << 8) | (static_cast<std::uint32_t>(best_i) << 4) | static_cast<std::uint32_t>(best_j)});
        return;
    }

    // Face contact: the vertices of one box that lie inside the other form the contact patch.
    constexpr float kInsideTolerance = 1.0e-3F;
    const std::size_t before = out.size();
    const std::uint32_t patch = (static_cast<std::uint32_t>(best_kind) << 8) | (static_cast<std::uint32_t>(best_i) << 4);
    if (best_kind == 0) {
        const std::array<Vec3, 8> vertices = box_vertices(pb, B, hb);
        for (std::uint32_t i = 0; i < 8; ++i)
            if (inside_box(vertices[i], pa, A, ha, kInsideTolerance))
                out.push_back({vertices[i], n, std::max(component(ha, best_i) - (vertices[i] - pa).dot(n), 0.0F), patch | i});
    } else {
        const std::array<Vec3, 8> vertices = box_vertices(pa, A, ha);
        for (std::uint32_t i = 0; i < 8; ++i)
            if (inside_box(vertices[i], pb, B, hb, kInsideTolerance))
                out.push_back({vertices[i], n, std::max(component(hb, best_i) + (vertices[i] - pb).dot(n), 0.0F), patch | i});
    }
    if (out.size() == before) {
        // Numerical fallback (for example boxes touching only along an edge of the patch): one contact
        // at the deepest point of b along -n.
        Vec3 point = pb;
        for (int k = 0; k < 3; ++k) {
            const float s = B.axis[static_cast<std::size_t>(k)].dot(n) > 0.0F ? -1.0F : 1.0F;
            point = point + B.axis[static_cast<std::size_t>(k)] * (s * component(hb, k));
        }
        out.push_back({point, n, best, 0xFFFFU});
    }
}
} // namespace

void PhysicsWorld::collide(std::size_t first, std::size_t second) {
    const Body* a = &bodies_[first];
    const Body* b = &bodies_[second];
    std::size_t ia = first, ib = second;
    // Normalize the order so the normal convention holds: plane first; box before sphere.
    const bool swap = (b->shape.type == ShapeType::Plane && a->shape.type != ShapeType::Plane) ||
                      (a->shape.type == ShapeType::Sphere && b->shape.type == ShapeType::Box);
    if (swap) { std::swap(a, b); std::swap(ia, ib); }

    std::vector<RawContact> raw;
    const ShapeType ta = a->shape.type, tb = b->shape.type;
    if (ta == ShapeType::Plane) {
        if (tb == ShapeType::Sphere) plane_sphere(a->shape, b->position, b->shape.radius, raw);
        else if (tb == ShapeType::Box) plane_box(a->shape, b->position, axes_of(b->rotation), b->shape.half_extents, raw);
    } else if (ta == ShapeType::Sphere && tb == ShapeType::Sphere) {
        sphere_sphere(a->position, a->shape.radius, b->position, b->shape.radius, raw);
    } else if (ta == ShapeType::Box && tb == ShapeType::Sphere) {
        box_sphere(a->position, a->rotation, a->shape.half_extents, b->position, b->shape.radius, raw);
    } else if (ta == ShapeType::Box && tb == ShapeType::Box) {
        box_box(a->position, axes_of(a->rotation), a->shape.half_extents, b->position, axes_of(b->rotation),
                b->shape.half_extents, raw);
    }
    for (const RawContact& c : raw)
        contacts_.push_back({id_of(ia), id_of(ib), c.point, c.normal, c.penetration, c.feature});
}

// ---- Solver ----------------------------------------------------------------------------------

void PhysicsWorld::solve() {
    struct Constraint {
        std::size_t a, b;
        Vec3 ra, rb, n, t1, t2;
        float mass_n, mass_t1, mass_t2, target, friction;
        float pn{0.0F}, pt1{0.0F}, pt2{0.0F};
        std::array<std::uint32_t, 5> key;
    };
    const auto velocity_at = [](const Body& body, const Vec3& r) {
        return body.linear_velocity + body.angular_velocity.cross(r);
    };
    const auto effective_mass = [](const Body& A, const Body& B, const Vec3& ra, const Vec3& rb, const Vec3& d) {
        const Vec3 ia = apply_inverse_inertia(A.rotation, A.inverse_inertia_local, ra.cross(d)).cross(ra);
        const Vec3 ib = apply_inverse_inertia(B.rotation, B.inverse_inertia_local, rb.cross(d)).cross(rb);
        const float k = A.inverse_mass + B.inverse_mass + d.dot(ia + ib);
        return k > kEpsilon ? 1.0F / k : 0.0F;
    };

    std::vector<Constraint> constraints;
    constraints.reserve(contacts_.size());
    for (const Contact& c : contacts_) {
        Constraint k{};
        k.a = c.a.index;
        k.b = c.b.index;
        const Body& A = bodies_[k.a];
        const Body& B = bodies_[k.b];
        k.ra = c.point - A.position;
        k.rb = c.point - B.position;
        k.n = c.normal;
        const Vec3 relative = velocity_at(B, k.rb) - velocity_at(A, k.ra);
        const float vn = relative.dot(k.n);
        const Vec3 tangential = relative - k.n * vn;
        k.t1 = tangential.length() > 1.0e-4F ? tangential.normalized() : perpendicular_to(k.n);
        k.t2 = k.n.cross(k.t1);
        k.mass_n = effective_mass(A, B, k.ra, k.rb, k.n);
        k.mass_t1 = effective_mass(A, B, k.ra, k.rb, k.t1);
        k.mass_t2 = effective_mass(A, B, k.ra, k.rb, k.t2);
        const float restitution = std::max(A.restitution, B.restitution);
        // Overlap is removed by a separate position correction, so it adds no kinetic energy here.
        k.target = (restitution > 0.0F && vn < -settings_.restitution_threshold) ? -restitution * vn : 0.0F;
        k.friction = std::sqrt(A.friction * B.friction);
        k.key = {c.a.index, c.a.generation, c.b.index, c.b.generation, c.feature};
        constraints.push_back(k);
    }

    const auto apply = [this](Constraint& k, const Vec3& impulse) {
        Body& A = bodies_[k.a];
        Body& B = bodies_[k.b];
        A.linear_velocity = A.linear_velocity - impulse * A.inverse_mass;
        A.angular_velocity = A.angular_velocity - apply_inverse_inertia(A.rotation, A.inverse_inertia_local, k.ra.cross(impulse));
        B.linear_velocity = B.linear_velocity + impulse * B.inverse_mass;
        B.angular_velocity = B.angular_velocity + apply_inverse_inertia(B.rotation, B.inverse_inertia_local, k.rb.cross(impulse));
    };

    // Warm start: begin from the impulses the same contact needed in the previous step.
    for (Constraint& k : constraints) {
        const auto cached = cache_.find(k.key);
        if (cached == cache_.end()) continue;
        k.pn = cached->second.normal;
        k.pt1 = cached->second.friction.dot(k.t1);
        k.pt2 = cached->second.friction.dot(k.t2);
        apply(k, k.n * k.pn + k.t1 * k.pt1 + k.t2 * k.pt2);
    }

    for (int iteration = 0; iteration < settings_.solver_iterations; ++iteration) {
        for (Constraint& k : constraints) {
            Body& A = bodies_[k.a];
            Body& B = bodies_[k.b];
            // Friction first, limited by the normal impulse accumulated so far.
            const float limit = k.friction * k.pn;
            Vec3 relative = velocity_at(B, k.rb) - velocity_at(A, k.ra);
            float lambda = -relative.dot(k.t1) * k.mass_t1;
            float next = std::clamp(k.pt1 + lambda, -limit, limit);
            lambda = next - k.pt1;
            k.pt1 = next;
            apply(k, k.t1 * lambda);
            relative = velocity_at(B, k.rb) - velocity_at(A, k.ra);
            lambda = -relative.dot(k.t2) * k.mass_t2;
            next = std::clamp(k.pt2 + lambda, -limit, limit);
            lambda = next - k.pt2;
            k.pt2 = next;
            apply(k, k.t2 * lambda);
            // Then the non-penetration constraint: the separating speed must reach the target.
            relative = velocity_at(B, k.rb) - velocity_at(A, k.ra);
            lambda = (k.target - relative.dot(k.n)) * k.mass_n;
            next = std::max(k.pn + lambda, 0.0F);
            lambda = next - k.pn;
            k.pn = next;
            apply(k, k.n * lambda);
        }
    }

    cache_.clear();
    for (const Constraint& k : constraints) cache_[k.key] = {k.pn, k.t1 * k.pt1 + k.t2 * k.pt2};
}

void PhysicsWorld::correct_positions(float seconds) {
    // Push overlapping bodies apart along each contact normal, weighted by inverse mass. The overlap that
    // the velocity solve already removed this step (relative speed times the step) is not corrected twice.
    for (const Contact& c : contacts_) {
        Body& A = bodies_[c.a.index];
        Body& B = bodies_[c.b.index];
        const Vec3 ra = c.point - A.position;
        const Vec3 rb = c.point - B.position;
        const float separating_speed = ((B.linear_velocity + B.angular_velocity.cross(rb)) -
                                        (A.linear_velocity + A.angular_velocity.cross(ra))).dot(c.normal);
        const float remaining = c.penetration - separating_speed * seconds;
        const float amount = std::min(std::max(remaining - settings_.penetration_slop, 0.0F) * settings_.correction_factor,
                                      settings_.max_correction_speed * seconds);
        const float total = A.inverse_mass + B.inverse_mass;
        if (amount <= 0.0F || total <= 0.0F) continue;
        A.position = A.position - c.normal * (amount * A.inverse_mass / total);
        B.position = B.position + c.normal * (amount * B.inverse_mass / total);
    }
}

// ---- Stepping --------------------------------------------------------------------------------

void PhysicsWorld::step(float seconds) {
    if (!valid_positive(seconds)) return;
    for (Body& body : bodies_) {
        if (!body.alive || body.inverse_mass == 0.0F) continue;
        body.linear_velocity = (body.linear_velocity + settings_.gravity * seconds) / (1.0F + body.linear_damping * seconds);
        body.angular_velocity = body.angular_velocity / (1.0F + body.angular_damping * seconds);
    }

    contacts_.clear();
    for (const auto& pair : find_pairs()) collide(pair.first, pair.second);
    solve();
    correct_positions(seconds);

    for (Body& body : bodies_) {
        if (!body.alive || body.inverse_mass == 0.0F) continue;
        body.position = body.position + body.linear_velocity * seconds;
        const Vec3& w = body.angular_velocity;
        const Quaternion spin{w.x, w.y, w.z, 0.0F};
        const Quaternion delta = spin * body.rotation;
        body.rotation = Quaternion{body.rotation.x + 0.5F * seconds * delta.x, body.rotation.y + 0.5F * seconds * delta.y,
                                   body.rotation.z + 0.5F * seconds * delta.z, body.rotation.w + 0.5F * seconds * delta.w}
                            .normalized();
    }
}

int PhysicsWorld::update(float frame_seconds) {
    if (!std::isfinite(frame_seconds) || frame_seconds <= 0.0F) return 0;
    const float cap = settings_.fixed_step * static_cast<float>(settings_.max_steps_per_update);
    accumulator_ += std::min(frame_seconds, cap);
    int steps = 0;
    while (accumulator_ >= settings_.fixed_step && steps < settings_.max_steps_per_update) {
        step(settings_.fixed_step);
        accumulator_ -= settings_.fixed_step;
        ++steps;
    }
    return steps;
}

// ---- Raycast ---------------------------------------------------------------------------------

std::optional<RaycastHit> PhysicsWorld::raycast(const Ray& ray, float max_distance) const {
    if (!ray.origin.is_finite() || !ray.direction.is_finite() || !std::isfinite(max_distance) || max_distance <= 0.0F)
        return std::nullopt;
    std::optional<RaycastHit> best;
    const auto consider = [&](std::size_t index, float distance, const Vec3& normal) {
        if (distance < 0.0F || distance > max_distance) return;
        if (!best || distance < best->distance) best = RaycastHit{id_of(index), distance, ray.at(distance), normal};
    };
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const Body& body = bodies_[i];
        if (!body.alive) continue;
        switch (body.shape.type) {
            case ShapeType::Sphere: {
                const Vec3 offset = ray.origin - body.position;
                const float b = offset.dot(ray.direction);
                const float c = offset.length_squared() - body.shape.radius * body.shape.radius;
                const float discriminant = b * b - c;
                if (discriminant < 0.0F) break;
                float t = -b - std::sqrt(discriminant);
                if (t < 0.0F) t = -b + std::sqrt(discriminant);  // Origin inside the sphere.
                if (t < 0.0F) break;
                consider(i, t, (ray.at(t) - body.position).normalized());
                break;
            }
            case ShapeType::Box: {
                const Quaternion inverse = body.rotation.conjugate();
                const Ray local{inverse.rotate(ray.origin - body.position), inverse.rotate(ray.direction)};
                const Vec3 h = body.shape.half_extents;
                const auto hit = intersect_ray_aabb(local, -h, h);
                if (!hit) break;
                const Vec3 p = local.at(*hit);
                int axis = 0;
                float largest = -1.0F;
                for (int a = 0; a < 3; ++a) {
                    const float scaled = std::fabs(component(p, a)) / component(h, a);
                    if (scaled > largest) { largest = scaled; axis = a; }
                }
                Vec3 local_normal{0, 0, 0};
                const float sign = component(p, axis) >= 0.0F ? 1.0F : -1.0F;
                if (axis == 0) local_normal.x = sign; else if (axis == 1) local_normal.y = sign; else local_normal.z = sign;
                consider(i, *hit, body.rotation.rotate(local_normal));
                break;
            }
            case ShapeType::Plane: {
                const auto hit = intersect_ray_plane(ray, Plane{body.shape.normal, body.shape.offset});
                if (!hit) break;
                const float side = body.shape.normal.dot(ray.origin) - body.shape.offset;
                consider(i, *hit, side >= 0.0F ? body.shape.normal : -body.shape.normal);
                break;
            }
        }
    }
    return best;
}

} // namespace a3d::physics
