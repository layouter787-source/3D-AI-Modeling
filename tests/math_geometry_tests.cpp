#include <cmath>
#include <iostream>
#include <limits>
#include "a3d/camera/orbit_camera.hpp"
#include "a3d/math/geometry.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}
bool near(float a, float b, float e = 1.0e-4F) { return std::fabs(a - b) <= e; }

a3d::Ray ray(a3d::Vec3 o, a3d::Vec3 d) { return a3d::Ray::make(o, d).value(); }

float distance_to_ray(const a3d::Ray& r, const a3d::Vec3& p) {
    const a3d::Vec3 to_point = p - r.origin;
    const float along = to_point.dot(r.direction);
    return (to_point - r.direction * along).length();
}

bool matrices_close(const a3d::Mat4& a, const a3d::Mat4& b, float e = 1.0e-4F) {
    for (std::size_t i = 0; i < 16; ++i) if (std::fabs(a.values[i] - b.values[i]) > e) return false;
    return true;
}
} // namespace

int main() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    // Ray and plane construction
    const auto made = a3d::Ray::make({1, 2, 3}, {0, 0, 5});
    check(made && near(made.value().direction.z, 1.0F) && near(made.value().direction.length(), 1.0F), "Ray normalizes its direction");
    check(!a3d::Ray::make({0, 0, 0}, {0, 0, 0}), "Ray rejects zero direction");
    check(!a3d::Ray::make({nan, 0, 0}, {0, 0, 1}), "Ray rejects NaN origin");
    check(!a3d::Ray::make({0, 0, 0}, {inf, 0, 0}), "Ray rejects infinite direction");
    check(near(ray({0, 0, 0}, {0, 0, 1}).at(2.5F).z, 2.5F), "Ray::at evaluates a point");
    check(!a3d::Plane::from_point_normal({0, 0, 0}, {0, 0, 0}), "Plane rejects zero normal");
    check(!a3d::Plane::from_point_normal({0, nan, 0}, {0, 1, 0}), "Plane rejects NaN point");

    // Ray vs plane
    const auto ground = a3d::Plane::from_point_normal({0, 1, 0}, {0, 3, 0}).value();
    check(near(ground.distance, 1.0F) && near(ground.normal.y, 1.0F), "Plane stores a unit normal and offset");
    const auto plane_hit = a3d::intersect_ray_plane(ray({0, 5, 0}, {0, -1, 0}), ground);
    check(plane_hit && near(*plane_hit, 4.0F), "Ray hits plane below");
    check(!a3d::intersect_ray_plane(ray({0, 5, 0}, {0, 1, 0}), ground), "Plane behind the ray is a miss");
    check(!a3d::intersect_ray_plane(ray({0, 5, 0}, {1, 0, 0}), ground), "Ray parallel to plane misses");
    const auto on_plane = a3d::intersect_ray_plane(ray({0, 1, 0}, {0, -1, 0}), ground);
    check(on_plane && near(*on_plane, 0.0F), "Origin on plane hits at distance 0");

    // Ray vs AABB
    const a3d::Vec3 lo{-1, -1, -1}, hi{1, 1, 1};
    const auto box_hit = a3d::intersect_ray_aabb(ray({0, 0, 5}, {0, 0, -1}), lo, hi);
    check(box_hit && near(*box_hit, 4.0F), "Ray hits box from outside");
    const auto inside = a3d::intersect_ray_aabb(ray({0, 0, 0}, {1, 1, 1}), lo, hi);
    check(inside && near(*inside, 0.0F), "Origin inside box hits at distance 0");
    check(!a3d::intersect_ray_aabb(ray({0, 5, 5}, {0, 0, -1}), lo, hi), "Ray passing beside box misses");
    check(!a3d::intersect_ray_aabb(ray({0, 0, 5}, {0, 0, 1}), lo, hi), "Box behind the ray misses");
    check(a3d::intersect_ray_aabb(ray({0, 0.5F, 5}, {0, 0, -1}), lo, hi).has_value(), "Axis-aligned ray inside both other slabs hits");
    check(!a3d::intersect_ray_aabb(ray({2, 0, 5}, {0, 0, -1}), lo, hi), "Axis-aligned ray outside a slab misses");
    check(a3d::intersect_ray_aabb(ray({1, 0, 5}, {0, 0, -1}), lo, hi).has_value(), "Ray grazing a face hits");
    check(!a3d::intersect_ray_aabb(ray({0, 0, 5}, {0, 0, -1}), hi, lo), "Inverted box bounds miss");
    check(!a3d::intersect_ray_aabb(ray({0, 0, 5}, {0, 0, -1}), {nan, 0, 0}, hi), "Non-finite box bounds miss");

    // Ray vs triangle
    const a3d::Vec3 a{0, 0, 0}, b{2, 0, 0}, c{0, 2, 0};
    const auto tri_hit = a3d::intersect_ray_triangle(ray({0.5F, 0.5F, 3}, {0, 0, -1}), a, b, c);
    check(tri_hit && near(*tri_hit, 3.0F), "Ray hits triangle from the front");
    const auto back_hit = a3d::intersect_ray_triangle(ray({0.5F, 0.5F, -3}, {0, 0, 1}), a, b, c);
    check(back_hit && near(*back_hit, 3.0F), "Triangle is double-sided");
    check(!a3d::intersect_ray_triangle(ray({1.5F, 1.5F, 3}, {0, 0, -1}), a, b, c), "Ray outside the triangle misses");
    check(!a3d::intersect_ray_triangle(ray({0.5F, 0.5F, -3}, {0, 0, -1}), a, b, c), "Triangle behind the ray misses");
    check(!a3d::intersect_ray_triangle(ray({0.5F, 0.5F, 3}, {1, 0, 0}), a, b, c), "Ray parallel to triangle misses");
    check(a3d::intersect_ray_triangle(ray({1, 0, 3}, {0, 0, -1}), a, b, c).has_value(), "Ray through an edge hits");
    check(a3d::intersect_ray_triangle(ray({0, 0, 3}, {0, 0, -1}), a, b, c).has_value(), "Ray through a vertex hits");
    check(!a3d::intersect_ray_triangle(ray({1, 1, 3}, {0, 0, -1}), a, {1, 1, 0}, {2, 2, 0}), "Degenerate (collinear) triangle never hits");

    // Matrix inversion
    check(matrices_close(*a3d::invert(a3d::Mat4::identity()), a3d::Mat4::identity()), "Inverse of identity is identity");
    const a3d::Mat4 model = a3d::Mat4::translation({3, -2, 5}) *
                            a3d::Mat4::rotation(a3d::Quaternion::from_euler_xyz({0.5F, -1.2F, 2.0F})) *
                            a3d::Mat4::scale({2, 0.5F, 3});
    const auto model_inverse = a3d::invert(model);
    check(model_inverse && matrices_close(model * *model_inverse, a3d::Mat4::identity()), "M * inverse(M) is identity for a TRS matrix");
    check(!a3d::invert(a3d::Mat4::scale({1, 0, 1})), "Singular matrix has no inverse");
    check(!a3d::invert(a3d::Mat4{}), "Zero matrix has no inverse");
    a3d::Mat4 poisoned = a3d::Mat4::identity();
    poisoned.values[5] = nan;
    check(!a3d::invert(poisoned), "Matrix with NaN has no inverse");

    // Screen rays and projection, using the real editor camera
    a3d::OrbitCamera camera;
    const a3d::Mat4 view = camera.view_matrix();
    const a3d::Mat4 projection = camera.projection_matrix(16.0F / 9.0F).value();
    const float width = 1600.0F, height = 900.0F;

    const auto center = a3d::screen_ray(view, projection, width * 0.5F, height * 0.5F, width, height);
    check(center && distance_to_ray(center.value(), camera.target()) < 1.0e-3F, "Center pixel ray passes through the orbit target");
    const a3d::Vec3 forward = (camera.target() - camera.position()).normalized();
    check(center && center.value().direction.dot(forward) > 0.9999F, "Center ray points along the camera forward axis");
    const auto left = a3d::screen_ray(view, projection, 0.0F, height * 0.5F, width, height);
    const auto right = a3d::screen_ray(view, projection, width, height * 0.5F, width, height);
    check(left && right && left.value().direction.dot(right.value().direction) < 0.9F, "Left and right edge rays diverge");
    const auto top = a3d::screen_ray(view, projection, width * 0.5F, 0.0F, width, height);
    const auto bottom = a3d::screen_ray(view, projection, width * 0.5F, height, width, height);
    check(top && bottom && top.value().direction.y > bottom.value().direction.y, "Pixel Y grows downward (top ray points higher)");

    bool round_trip = true;
    const a3d::Vec3 samples[] = {{0, 0, 0}, {1.5F, 0.5F, -2}, {-3, 2, 1}, {0.2F, -1, 4}};
    for (const a3d::Vec3& world : samples) {
        const auto pixel = a3d::project_to_screen(view, projection, world, width, height);
        if (!pixel) { round_trip = false; continue; }
        const auto picked = a3d::screen_ray(view, projection, pixel.value().x, pixel.value().y, width, height);
        round_trip = round_trip && picked && distance_to_ray(picked.value(), world) < 2.0e-3F;
    }
    check(round_trip, "project_to_screen then screen_ray passes through the original point");
    const auto target_pixel = a3d::project_to_screen(view, projection, camera.target(), width, height);
    check(target_pixel && near(target_pixel.value().x, width * 0.5F, 0.05F) && near(target_pixel.value().y, height * 0.5F, 0.05F),
          "Orbit target projects to the viewport center");
    check(target_pixel && target_pixel.value().z > -1.0F && target_pixel.value().z < 1.0F, "Visible point has depth inside [-1, 1]");

    const auto behind = a3d::project_to_screen(view, projection, camera.position() - forward * 2.0F, width, height);
    check(!behind, "Point behind the camera cannot be projected");
    check(!a3d::screen_ray(view, projection, 10, 10, 0, height), "Zero viewport width is rejected");
    check(!a3d::screen_ray(view, projection, nan, 10, width, height), "NaN pixel is rejected");
    check(!a3d::screen_ray(a3d::Mat4{}, projection, 10, 10, width, height), "Non-invertible view is rejected");

    // Picking end to end: click the pixel where a box projects and hit that box.
    const a3d::Vec3 box_center{1.5F, 0.5F, -2};
    const auto box_pixel = a3d::project_to_screen(view, projection, box_center, width, height).value();
    const auto pick = a3d::screen_ray(view, projection, box_pixel.x, box_pixel.y, width, height).value();
    const a3d::Vec3 half{0.5F, 0.5F, 0.5F};
    check(a3d::intersect_ray_aabb(pick, box_center - half, box_center + half).has_value(), "Clicking a box's pixel picks the box");
    check(!a3d::intersect_ray_aabb(pick, box_center + a3d::Vec3{4, 0, 0} - half, box_center + a3d::Vec3{4, 0, 0} + half), "Clicking does not pick a distant box");

    return failures == 0 ? 0 : 1;
}
