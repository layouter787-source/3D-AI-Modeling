#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <set>
#include "a3d/physics/physics_world.hpp"

using namespace a3d;
using namespace a3d::physics;

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}
bool near(float a, float b, float e) { return std::fabs(a - b) <= e; }

BodyId make(PhysicsWorld& w, const BodyDesc& d) { return w.create_body(d).value(); }

BodyDesc sphere_desc(const Vec3& p, float radius = 0.5F, float mass = 1.0F, float restitution = 0.0F) {
    BodyDesc d;
    d.shape = Shape::sphere(radius);
    d.position = p;
    d.mass = mass;
    d.restitution = restitution;
    return d;
}
BodyDesc box_desc(const Vec3& p, const Vec3& half = {0.5F, 0.5F, 0.5F}, float mass = 1.0F) {
    BodyDesc d;
    d.shape = Shape::box(half);
    d.position = p;
    d.mass = mass;
    d.restitution = 0.0F;
    return d;
}
BodyDesc ground_desc(float friction = 0.5F) {
    BodyDesc d;
    d.shape = Shape::plane({0, 1, 0}, 0.0F);
    d.mass = 0.0F;
    d.restitution = 0.0F;
    d.friction = friction;
    return d;
}
void run(PhysicsWorld& w, int steps) { for (int i = 0; i < steps; ++i) w.step(w.settings().fixed_step); }

// Small deterministic generator so tests do not depend on platform random functions.
struct Lcg {
    std::uint32_t s{12345};
    float next() { s = s * 1664525U + 1013904223U; return static_cast<float>((s >> 8) & 0xFFFFU) / 65535.0F; }
};

// Builds a column of unit boxes with a 1 cm gap, runs it for eight seconds and reports whether it still stands.
bool column_stands(int boxes, int solver_iterations) {
    WorldSettings s;
    s.solver_iterations = solver_iterations;
    PhysicsWorld w(s);
    (void)make(w, ground_desc(0.6F));
    std::vector<BodyId> ids;
    for (int i = 0; i < boxes; ++i) {
        BodyDesc d = box_desc({0, 0.5F + 1.01F * static_cast<float>(i), 0});
        d.friction = 0.6F;
        ids.push_back(make(w, d));
    }
    run(w, 480);
    float drift = 0.0F, speed = 0.0F;
    for (const BodyId id : ids) {
        const BodyState st = *w.state(id);
        drift = std::max(drift, std::hypot(st.position.x, st.position.z));
        speed = std::max(speed, st.linear_velocity.length());
    }
    const float ideal_top = 0.5F + static_cast<float>(boxes - 1);
    return w.state(ids.back())->position.y > ideal_top - 0.25F && drift < 0.15F && speed < 0.05F;
}
} // namespace

int main() {
    {   // Validation and handles
        PhysicsWorld w;
        BodyDesc bad = sphere_desc({0, 0, 0});
        bad.shape.radius = 0.0F;
        check(!w.create_body(bad), "A zero-radius sphere is rejected");
        BodyDesc nan_body = sphere_desc({std::numeric_limits<float>::quiet_NaN(), 0, 0});
        check(!w.create_body(nan_body), "A NaN position is rejected");
        BodyDesc flat = box_desc({0, 0, 0}, {1, 0, 1});
        check(!w.create_body(flat), "A box with a zero half extent is rejected");
        BodyDesc dynamic_plane = ground_desc();
        dynamic_plane.mass = 1.0F;
        check(!w.create_body(dynamic_plane), "A dynamic plane is rejected");
        BodyDesc zero_normal = ground_desc();
        zero_normal.shape.normal = {0, 0, 0};
        check(!w.create_body(zero_normal), "A plane with a zero normal is rejected");
        BodyDesc over = sphere_desc({0, 0, 0});
        over.restitution = 1.5F;
        check(!w.create_body(over), "Restitution above 1 is rejected");
        const BodyId id = make(w, sphere_desc({0, 1, 0}));
        check(w.exists(id) && w.body_count() == 1, "A valid body is created");
        check(static_cast<bool>(w.destroy_body(id)) && !w.exists(id) && w.body_count() == 0, "A body can be destroyed");
        check(!w.destroy_body(id) && !w.state(id), "A destroyed handle is stale");
        const BodyId reused = make(w, sphere_desc({0, 2, 0}));
        check(reused.index == id.index && reused != id && !w.exists(id) && w.exists(reused), "A reused slot gets a new generation");
        WorldSettings small;
        small.max_bodies = 2;
        PhysicsWorld tiny(small);
        (void)make(tiny, sphere_desc({0, 0, 0}));
        (void)make(tiny, sphere_desc({5, 0, 0}));
        check(!tiny.create_body(sphere_desc({9, 0, 0})), "The body limit is enforced");
    }
    {   // Free fall matches the semi-implicit Euler integration
        PhysicsWorld w;
        BodyDesc d = sphere_desc({0, 100, 0});
        d.linear_damping = 0.0F;
        const BodyId b = make(w, d);
        run(w, 60);
        const BodyState st = *w.state(b);
        check(near(st.linear_velocity.y, -9.81F, 0.01F), "After 1 s the speed is g * t");
        const float expected = 100.0F - 0.5F * 9.81F * (1.0F / 3600.0F) * 60.0F * 61.0F;
        check(near(st.position.y, expected, 0.01F), "After 1 s the height matches the integrator exactly");
        check(near(st.position.y, 100.0F - 4.905F, 0.1F), "And is within 0.1 m of the continuous solution");
    }
    {   // Sphere resting on the ground
        PhysicsWorld w;
        (void)make(w, ground_desc());
        const BodyId b = make(w, sphere_desc({0, 2, 0}));
        run(w, 240);
        const BodyState st = *w.state(b);
        check(near(st.position.y, 0.5F, 0.02F), "A sphere comes to rest on the plane");
        check(st.linear_velocity.length() < 0.05F, "A resting sphere has almost no velocity");
    }
    {   // Bounce height follows restitution squared
        const auto bounce_height = [](float restitution) {
            PhysicsWorld w;
            BodyDesc g = ground_desc();
            g.restitution = restitution;
            (void)make(w, g);
            BodyDesc d = sphere_desc({0, 3.5F, 0}, 0.5F, 1.0F, restitution);
            d.linear_damping = 0.0F;
            const BodyId b = make(w, d);
            bool bounced = false;
            float peak = 0.0F, last_vy = 0.0F;
            for (int i = 0; i < 400; ++i) {
                w.step(w.settings().fixed_step);
                const BodyState st = *w.state(b);
                if (st.linear_velocity.y > 0.5F) bounced = true;
                if (bounced) peak = std::max(peak, st.position.y);
                if (bounced && last_vy > 0.0F && st.linear_velocity.y <= 0.0F) break;
                last_vy = st.linear_velocity.y;
            }
            return bounced ? peak - 0.5F : 0.0F;
        };
        const float drop = 3.0F;
        check(near(bounce_height(0.5F), 0.25F * drop, 0.1F * drop), "With restitution 0.5 the bounce rises to about 0.25 of the drop");
        check(near(bounce_height(0.8F), 0.64F * drop, 0.1F * drop), "With restitution 0.8 the bounce rises to about 0.64 of the drop");
        check(bounce_height(0.0F) < 0.05F, "With restitution 0 the sphere does not bounce");
    }
    {   // Box resting on the ground stays flat and still
        PhysicsWorld w;
        (void)make(w, ground_desc());
        const BodyId b = make(w, box_desc({0, 1.5F, 0}));
        run(w, 240);
        const BodyState st = *w.state(b);
        check(near(st.position.y, 0.5F, 0.02F), "A box comes to rest on the ground");
        check(st.linear_velocity.length() < 0.05F && st.angular_velocity.length() < 0.05F, "A resting box has almost no velocity");
        check(std::fabs(st.rotation.x) < 0.01F && std::fabs(st.rotation.z) < 0.01F, "A box dropped flat stays level");
        check(near(st.position.x, 0.0F, 0.02F) && near(st.position.z, 0.0F, 0.02F), "A box dropped flat does not drift sideways");
    }
    {   // Tilted box settles flat on one face
        PhysicsWorld w;
        (void)make(w, ground_desc(0.8F));
        BodyDesc d = box_desc({0, 1.5F, 0});
        d.rotation = Quaternion::from_euler_xyz({0.5F, 0.0F, 0.4F});
        const BodyId b = make(w, d);
        run(w, 360);
        const BodyState st = *w.state(b);
        check(st.linear_velocity.length() < 0.1F && st.angular_velocity.length() < 0.1F, "A tilted box comes to rest");
        check(near(st.position.y, 0.5F, 0.05F), "A tilted box ends lying on a face (center height 0.5)");
    }
    {   // Head-on elastic collision of equal spheres exchanges velocities and conserves energy
        WorldSettings s;
        s.gravity = {0, 0, 0};
        PhysicsWorld w(s);
        BodyDesc a = sphere_desc({-2, 0, 0}, 0.5F, 1.0F, 1.0F);
        a.linear_velocity = {4, 0, 0};
        a.linear_damping = 0.0F;
        a.friction = 0.0F;
        BodyDesc b = sphere_desc({2, 0, 0}, 0.5F, 1.0F, 1.0F);
        b.linear_damping = 0.0F;
        b.friction = 0.0F;
        const BodyId ia = make(w, a);
        const BodyId ib = make(w, b);
        const float energy_before = 0.5F * 16.0F;
        run(w, 120);
        const BodyState sa = *w.state(ia);
        const BodyState sb = *w.state(ib);
        check(near(sa.linear_velocity.x, 0.0F, 0.1F) && near(sb.linear_velocity.x, 4.0F, 0.1F), "Equal masses exchange velocities");
        check(near(sa.linear_velocity.x + sb.linear_velocity.x, 4.0F, 0.05F), "Momentum is conserved");
        const float energy_after = 0.5F * (sa.linear_velocity.length_squared() + sb.linear_velocity.length_squared());
        check(near(energy_after, energy_before, 0.05F * energy_before), "Kinetic energy is conserved within 5%");
    }
    {   // Unequal masses: heavy ball barely slows down, light ball flies off
        WorldSettings s;
        s.gravity = {0, 0, 0};
        PhysicsWorld w(s);
        BodyDesc heavy = sphere_desc({-2, 0, 0}, 0.5F, 10.0F, 1.0F);
        heavy.linear_velocity = {2, 0, 0};
        heavy.linear_damping = 0.0F;
        BodyDesc light = sphere_desc({1, 0, 0}, 0.5F, 1.0F, 1.0F);
        light.linear_damping = 0.0F;
        const BodyId ih = make(w, heavy);
        const BodyId il = make(w, light);
        run(w, 120);
        const BodyState sh = *w.state(ih);
        const BodyState sl = *w.state(il);
        check(sl.linear_velocity.x > sh.linear_velocity.x && sl.linear_velocity.x > 3.0F, "The light ball leaves faster than the heavy one");
        check(near(10.0F * sh.linear_velocity.x + sl.linear_velocity.x, 20.0F, 0.2F), "Momentum is conserved with unequal masses");
    }
    {   // Friction: stopping distance of a sliding box
        const auto slide_distance = [](float friction) {
            PhysicsWorld w;
            (void)make(w, ground_desc(friction));
            BodyDesc d = box_desc({0, 0.5F, 0});
            d.friction = friction;
            d.linear_velocity = {5, 0, 0};
            d.linear_damping = 0.0F;
            d.angular_damping = 0.0F;
            const BodyId b = make(w, d);
            run(w, 300);
            return w.state(b)->position.x;
        };
        check(near(slide_distance(0.5F), 25.0F / (2.0F * 0.5F * 9.81F), 0.3F), "Stopping distance matches v^2 / (2 mu g) within 0.3 m");
        check(near(slide_distance(0.8F), 25.0F / (2.0F * 0.8F * 9.81F), 0.3F), "Also for a rougher surface (mu = 0.8)");
        check(slide_distance(0.0F) > 20.0F, "Without friction the box keeps sliding");
    }
    {   // Sphere rolls: friction turns sliding into spinning at the textbook speed
        PhysicsWorld w;
        (void)make(w, ground_desc(0.9F));
        BodyDesc d = sphere_desc({0, 0.5F, 0});
        d.friction = 0.9F;
        d.linear_velocity = {4, 0, 0};
        d.linear_damping = 0.0F;
        d.angular_damping = 0.0F;
        const BodyId b = make(w, d);
        run(w, 120);
        const BodyState st = *w.state(b);
        check(std::fabs(st.angular_velocity.z) > 1.0F, "A sliding sphere starts to spin from friction");
        check(near(st.linear_velocity.x, -st.angular_velocity.z * 0.5F, 0.1F), "After a while it rolls without slipping (v = w r)");
        check(near(st.linear_velocity.x, 4.0F * 5.0F / 7.0F, 0.15F), "And its speed is 5/7 of the start, as for a solid sphere");
    }
    {   // Sphere on a static box, and sphere starting inside a box is pushed out
        PhysicsWorld w;
        (void)make(w, box_desc({0, 0, 0}, {2, 0.5F, 2}, 0.0F));
        const BodyId ball = make(w, sphere_desc({0.3F, 3, 0.2F}));
        run(w, 240);
        check(near(w.state(ball)->position.y, 1.0F, 0.03F), "A sphere comes to rest on top of a static box");

        PhysicsWorld inside;
        (void)make(inside, box_desc({0, 0, 0}, {1, 1, 1}, 0.0F));
        const BodyId buried = make(inside, sphere_desc({0.1F, 0.6F, 0.0F}));
        run(inside, 120);
        check(inside.state(buried)->position.y > 1.3F, "A sphere that starts inside a box is pushed out of it");
    }
    {   // Stacks of boxes (1 cm gaps, eight seconds)
        check(column_stands(2, 20), "A stack of 2 boxes stays up");
        check(column_stands(5, 20), "A stack of 5 boxes stays up");
        check(column_stands(6, 20), "A stack of 6 boxes stays up at the default solver quality");
        check(column_stands(8, 50), "A stack of 8 boxes stays up with 50 solver iterations");
        PhysicsWorld w;
        (void)make(w, ground_desc(0.6F));
        const BodyId low = make(w, box_desc({0, 0.5F, 0}));
        const BodyId high = make(w, box_desc({0, 1.5F, 0}));
        run(w, 300);
        check(w.state(low)->linear_velocity.length() < 0.01F && w.state(high)->linear_velocity.length() < 0.01F,
              "A resting stack is truly still (warm starting removes jitter)");
    }
    {   // Box-box detection: separated, touching and overlapping, face and edge cases
        WorldSettings s;
        s.gravity = {0, 0, 0};
        PhysicsWorld w(s);
        (void)make(w, box_desc({0, 0, 0}, {0.5F, 0.5F, 0.5F}, 0.0F));
        const BodyId b = make(w, box_desc({1.2F, 0, 0}));
        w.step(w.settings().fixed_step);
        check(w.contacts().empty(), "Boxes 0.2 m apart do not touch");
        (void)w.set_position(b, {0.9F, 0, 0});
        w.step(w.settings().fixed_step);
        bool facing = !w.contacts().empty();
        for (const Contact& c : w.contacts()) facing = facing && c.normal.x > 0.99F && near(c.penetration, 0.1F, 0.02F);
        check(facing, "Overlapping boxes report contacts along +X with the right depth");
        check(w.contacts().size() >= 4, "A face contact produces a patch of at least 4 points");

        PhysicsWorld edges(s);
        BodyDesc ea = box_desc({0, 0, 0}, {0.5F, 0.5F, 0.5F}, 0.0F);
        ea.rotation = Quaternion::from_axis_angle({0, 0, 1}, 0.7853982F);
        (void)make(edges, ea);
        BodyDesc eb = box_desc({0, 1.3F, 0});
        eb.rotation = Quaternion::from_axis_angle({1, 0, 0}, 0.7853982F);
        (void)make(edges, eb);
        edges.step(edges.settings().fixed_step);
        check(edges.contacts().size() == 1 && edges.contacts()[0].normal.y > 0.9F, "Two crossed edges make one contact pointing up");
    }
    {   // Contact features stay the same from step to step (needed for warm starting)
        PhysicsWorld w;
        (void)make(w, ground_desc());
        (void)make(w, box_desc({0, 0.499F, 0}));
        w.step(w.settings().fixed_step);
        std::set<std::uint32_t> first;
        for (const Contact& c : w.contacts()) first.insert(c.feature);
        w.step(w.settings().fixed_step);
        std::set<std::uint32_t> second;
        for (const Contact& c : w.contacts()) second.insert(c.feature);
        check(first.size() == 4 && first == second, "A resting box keeps the same four contact features between steps");
    }
    {   // Broadphase equals brute force
        Lcg rng;
        PhysicsWorld w;
        struct Item { BodyId id; Vec3 p; float r; };
        std::vector<Item> items;
        for (int i = 0; i < 300; ++i) {
            const Vec3 p{rng.next() * 30.0F, rng.next() * 30.0F, rng.next() * 30.0F};
            const float r = 0.4F + rng.next();
            items.push_back({make(w, sphere_desc(p, r)), p, r});
        }
        std::set<std::pair<std::uint32_t, std::uint32_t>> brute;
        for (std::size_t i = 0; i < items.size(); ++i)
            for (std::size_t j = i + 1; j < items.size(); ++j) {
                const Vec3 d = items[i].p - items[j].p;
                const float r = items[i].r + items[j].r;
                if (std::fabs(d.x) <= r && std::fabs(d.y) <= r && std::fabs(d.z) <= r)
                    brute.insert({items[i].id.index, items[j].id.index});
            }
        std::set<std::pair<std::uint32_t, std::uint32_t>> fast;
        for (const auto& pair : w.broadphase_pairs()) fast.insert({pair.first.index, pair.second.index});
        check(!brute.empty() && fast == brute, "Sweep and prune finds exactly the pairs a brute-force test finds");
    }
    {   // Determinism: same inputs, same bits
        const auto simulate = [](PhysicsWorld& w) {
            (void)make(w, ground_desc());
            Lcg rng;
            std::vector<BodyId> ids;
            for (int i = 0; i < 60; ++i) {
                const Vec3 p{rng.next() * 6.0F - 3.0F, 1.0F + rng.next() * 8.0F, rng.next() * 6.0F - 3.0F};
                ids.push_back(make(w, (i % 2 == 0) ? sphere_desc(p, 0.4F) : box_desc(p, {0.4F, 0.3F, 0.4F})));
            }
            run(w, 150);
            return ids;
        };
        PhysicsWorld w1, w2;
        const auto i1 = simulate(w1);
        const auto i2 = simulate(w2);
        bool identical = i1.size() == i2.size();
        for (std::size_t i = 0; i < i1.size() && identical; ++i) {
            const BodyState a = *w1.state(i1[i]);
            const BodyState b = *w2.state(i2[i]);
            identical = std::memcmp(&a.position, &b.position, sizeof(Vec3)) == 0 &&
                        std::memcmp(&a.rotation, &b.rotation, sizeof(Quaternion)) == 0 &&
                        std::memcmp(&a.linear_velocity, &b.linear_velocity, sizeof(Vec3)) == 0;
        }
        check(identical, "Two identical simulations end in bit-identical states");
    }
    {   // Stress: a pile of mixed bodies stays finite and inside the container
        PhysicsWorld w;
        (void)make(w, ground_desc());
        for (const Vec3& n : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}}) {
            BodyDesc wall = ground_desc();
            wall.shape = Shape::plane(n, -4.0F);  // Walls 4 m from the origin, facing inward
            (void)make(w, wall);
        }
        Lcg rng;
        std::vector<BodyId> ids;
        for (int i = 0; i < 120; ++i) {
            const Vec3 p{rng.next() * 6.0F - 3.0F, 1.0F + rng.next() * 12.0F, rng.next() * 6.0F - 3.0F};
            ids.push_back(make(w, (i % 3 == 0) ? box_desc(p, {0.3F, 0.3F, 0.3F}, 1.0F) : sphere_desc(p, 0.3F)));
        }
        run(w, 300);
        bool finite = true, contained = true;
        for (const BodyId id : ids) {
            const BodyState st = *w.state(id);
            finite = finite && st.position.is_finite() && st.linear_velocity.is_finite() && st.rotation.is_finite();
            contained = contained && std::fabs(st.position.x) < 4.2F && std::fabs(st.position.z) < 4.2F && st.position.y > -0.2F;
        }
        check(finite, "One hundred and twenty bodies stay finite after 300 steps");
        check(contained, "No body escapes through the floor or walls");
    }
    {   // Fixed timestep accumulator
        PhysicsWorld w;
        check(w.update(0.001F) == 0, "A tiny frame takes no step yet");
        check(w.update(0.016F) == 1, "Accumulated time becomes one step");
        check(w.update(1.0F) == w.settings().max_steps_per_update, "A very long frame is capped to avoid a spiral of death");
        check(w.update(0.0F) == 0 && w.update(-1.0F) == 0 && w.update(std::numeric_limits<float>::quiet_NaN()) == 0, "Invalid frame times are ignored");
    }
    {   // Impulses
        WorldSettings s;
        s.gravity = {0, 0, 0};
        PhysicsWorld w(s);
        const BodyId b = make(w, sphere_desc({0, 0, 0}, 0.5F, 2.0F));
        (void)w.apply_impulse(b, {0, 5, 0}, {0, 0, 0});
        BodyState st = *w.state(b);
        check(near(st.linear_velocity.y, 2.5F, 1.0e-4F) && st.angular_velocity.length() < 1.0e-5F, "A central impulse changes only the linear velocity (J / m)");
        (void)w.set_linear_velocity(b, {0, 0, 0});
        (void)w.apply_impulse(b, {0, 0, 1}, {0.5F, 0, 0});
        st = *w.state(b);
        check(st.angular_velocity.length() > 0.5F && std::fabs(st.angular_velocity.y) > 0.5F, "An off-center impulse also spins the body");
        const BodyId fixed = make(w, box_desc({5, 0, 0}, {1, 1, 1}, 0.0F));
        (void)w.apply_impulse(fixed, {100, 0, 0}, {5, 0, 0});
        check(w.state(fixed)->linear_velocity.length() == 0.0F, "Static bodies ignore impulses");
        check(!w.apply_impulse(BodyId{}, {1, 0, 0}, {0, 0, 0}), "An impulse on an invalid body is an error");
    }
    {   // Raycast
        PhysicsWorld w;
        const BodyId near_sphere = make(w, sphere_desc({0, 0, 5}, 1.0F));
        (void)make(w, sphere_desc({0, 0, 12}, 1.0F));
        BodyDesc rotated = box_desc({10, 0, 0}, {1, 1, 1}, 0.0F);
        rotated.rotation = Quaternion::from_axis_angle({0, 1, 0}, 0.7853982F);
        const BodyId diamond = make(w, rotated);
        (void)make(w, ground_desc());

        const Ray forward = Ray::make({0, 0, 0}, {0, 0, 1}).value();
        const auto hit = w.raycast(forward, 100.0F);
        check(hit && hit->body == near_sphere && near(hit->distance, 4.0F, 1.0e-4F) && near(hit->normal.z, -1.0F, 1.0e-4F),
              "The ray hits the nearest sphere with the right distance and normal");
        check(!w.raycast(forward, 3.0F), "A hit beyond the maximum distance is ignored");
        const auto inside = w.raycast(Ray::make({0, 0, 5}, {0, 0, 1}).value(), 100.0F);
        check(inside && inside->body == near_sphere && near(inside->distance, 1.0F, 1.0e-4F), "From inside a sphere the ray exits through the far side");
        const auto box_hit = w.raycast(Ray::make({0, 0, 0}, {1, 0, 0}).value(), 100.0F);
        check(box_hit && box_hit->body == diamond && near(box_hit->distance, 10.0F - 1.4142135F, 1.0e-3F), "A box turned 45 degrees is hit at its corner");
        const auto down = w.raycast(Ray::make({20, 7, 0}, {0, -1, 0}).value(), 100.0F);
        check(down && near(down->distance, 7.0F, 1.0e-4F) && near(down->normal.y, 1.0F, 1.0e-4F), "A ray down hits the ground plane");
        check(!w.raycast(Ray::make({0, 5, 0}, {0, 1, 0}).value(), 100.0F), "A ray pointing away from everything misses");
    }
    return failures == 0 ? 0 : 1;
}
