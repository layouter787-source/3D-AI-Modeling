#pragma once
#include <optional>
#include "a3d/core/result.hpp"
#include "a3d/math/matrix4.hpp"
#include "a3d/math/vector3.hpp"

// Picking and projection helpers. Conventions are documented in docs/adr/ADR-003-coordinate-conventions.md:
// right-handed, +Y up, column-major matrices with column vectors, OpenGL clip space (z in [-1, 1]),
// screen pixels with the origin at the top-left and +Y pointing down.
namespace a3d {

struct Ray {
    Vec3 origin;
    Vec3 direction;  // Always unit length when created through make().

    // Fails when the origin or direction is not finite, or the direction is (nearly) zero.
    static Result<Ray> make(const Vec3& origin, const Vec3& direction);
    Vec3 at(float distance) const { return origin + direction * distance; }
};

struct Plane {
    Vec3 normal;     // Unit length when created through from_point_normal().
    float distance;  // dot(normal, p) == distance for points p on the plane.

    static Result<Plane> from_point_normal(const Vec3& point, const Vec3& normal);
};

// Each intersection returns the distance along the ray (>= 0), or nullopt when there is no hit.
// Hits behind the origin are misses. A ray starting inside a box hits it at distance 0.
std::optional<float> intersect_ray_plane(const Ray& ray, const Plane& plane);
std::optional<float> intersect_ray_aabb(const Ray& ray, const Vec3& minimum, const Vec3& maximum);
// Double-sided. Degenerate triangles never hit.
std::optional<float> intersect_ray_triangle(const Ray& ray, const Vec3& a, const Vec3& b, const Vec3& c);

// General 4x4 inverse. Returns nullopt for singular or non-finite matrices.
std::optional<Mat4> invert(const Mat4& matrix);

// Ray through a viewport pixel. The origin lies on the near plane.
Result<Ray> screen_ray(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                       float viewport_width, float viewport_height);

// Projects a world point to pixels. z is normalized device depth in [-1, 1] inside the view volume.
// Fails for points on or behind the camera plane.
Result<Vec3> project_to_screen(const Mat4& view, const Mat4& projection, const Vec3& point,
                               float viewport_width, float viewport_height);

} // namespace a3d
