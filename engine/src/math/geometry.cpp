#include "a3d/math/geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace a3d {
namespace {
using M = std::array<double, 16>;  // Column-major, like Mat4, but in double precision.
struct V4 { double x, y, z, w; };

M to_double(const Mat4& matrix) {
    M result{};
    for (std::size_t i = 0; i < 16; ++i) result[i] = static_cast<double>(matrix.values[i]);
    return result;
}

M multiply(const M& a, const M& b) {
    M result{};
    for (std::size_t column = 0; column < 4; ++column)
        for (std::size_t row = 0; row < 4; ++row) {
            double sum = 0.0;
            for (std::size_t k = 0; k < 4; ++k) sum += a[k * 4 + row] * b[column * 4 + k];
            result[column * 4 + row] = sum;
        }
    return result;
}

V4 transform(const M& m, double x, double y, double z, double w) {
    return {m[0] * x + m[4] * y + m[8] * z + m[12] * w, m[1] * x + m[5] * y + m[9] * z + m[13] * w,
            m[2] * x + m[6] * y + m[10] * z + m[14] * w, m[3] * x + m[7] * y + m[11] * z + m[15] * w};
}

// Gauss-Jordan elimination with partial pivoting.
bool invert_double(const M& m, M& out) {
    double scale = 0.0;
    for (const double value : m) {
        if (!std::isfinite(value)) return false;
        scale = std::max(scale, std::fabs(value));
    }
    if (scale == 0.0) return false;
    double a[4][8];
    for (std::size_t row = 0; row < 4; ++row)
        for (std::size_t column = 0; column < 4; ++column) {
            a[row][column] = m[column * 4 + row];
            a[row][4 + column] = row == column ? 1.0 : 0.0;
        }
    for (std::size_t column = 0; column < 4; ++column) {
        std::size_t pivot = column;
        for (std::size_t row = column + 1; row < 4; ++row)
            if (std::fabs(a[row][column]) > std::fabs(a[pivot][column])) pivot = row;
        if (std::fabs(a[pivot][column]) <= 1.0e-12 * scale) return false;
        if (pivot != column)
            for (std::size_t k = 0; k < 8; ++k) std::swap(a[pivot][k], a[column][k]);
        const double divisor = a[column][column];
        for (std::size_t k = 0; k < 8; ++k) a[column][k] /= divisor;
        for (std::size_t row = 0; row < 4; ++row) {
            if (row == column) continue;
            const double factor = a[row][column];
            if (factor == 0.0) continue;
            for (std::size_t k = 0; k < 8; ++k) a[row][k] -= factor * a[column][k];
        }
    }
    for (std::size_t row = 0; row < 4; ++row)
        for (std::size_t column = 0; column < 4; ++column) {
            const double value = a[row][4 + column];
            if (!std::isfinite(value)) return false;
            out[column * 4 + row] = value;
        }
    return true;
}

bool valid_viewport(float x, float y, float width, float height) {
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(width) && std::isfinite(height) &&
           width > 0.0F && height > 0.0F;
}
} // namespace

Result<Ray> Ray::make(const Vec3& origin, const Vec3& direction) {
    if (!origin.is_finite() || !direction.is_finite())
        return Result<Ray>::failure(ErrorCode::InvalidArgument, "Ray origin and direction must be finite");
    const Vec3 unit = direction.normalized();
    if (unit.length_squared() == 0.0F)
        return Result<Ray>::failure(ErrorCode::InvalidArgument, "Ray direction must not be zero");
    return Result<Ray>::success(Ray{origin, unit});
}

Result<Plane> Plane::from_point_normal(const Vec3& point, const Vec3& normal) {
    if (!point.is_finite() || !normal.is_finite())
        return Result<Plane>::failure(ErrorCode::InvalidArgument, "Plane point and normal must be finite");
    const Vec3 unit = normal.normalized();
    if (unit.length_squared() == 0.0F)
        return Result<Plane>::failure(ErrorCode::InvalidArgument, "Plane normal must not be zero");
    return Result<Plane>::success(Plane{unit, unit.dot(point)});
}

std::optional<float> intersect_ray_plane(const Ray& ray, const Plane& plane) {
    const float denominator = plane.normal.dot(ray.direction);
    if (std::fabs(denominator) < 1.0e-8F) return std::nullopt;  // Parallel to the plane.
    const float distance = (plane.distance - plane.normal.dot(ray.origin)) / denominator;
    if (!std::isfinite(distance) || distance < 0.0F) return std::nullopt;
    return distance;
}

std::optional<float> intersect_ray_aabb(const Ray& ray, const Vec3& minimum, const Vec3& maximum) {
    if (!minimum.is_finite() || !maximum.is_finite() || minimum.x > maximum.x || minimum.y > maximum.y ||
        minimum.z > maximum.z)
        return std::nullopt;
    const float origin[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
    const float direction[3] = {ray.direction.x, ray.direction.y, ray.direction.z};
    const float low[3] = {minimum.x, minimum.y, minimum.z};
    const float high[3] = {maximum.x, maximum.y, maximum.z};
    float entry = 0.0F;
    float exit = std::numeric_limits<float>::max();
    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(direction[axis]) < 1.0e-12F) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis]) return std::nullopt;
            continue;  // Parallel to this slab and inside it.
        }
        const float inverse = 1.0F / direction[axis];
        float near_t = (low[axis] - origin[axis]) * inverse;
        float far_t = (high[axis] - origin[axis]) * inverse;
        if (near_t > far_t) std::swap(near_t, far_t);
        entry = std::max(entry, near_t);
        exit = std::min(exit, far_t);
        if (entry > exit) return std::nullopt;
    }
    return entry;
}

std::optional<float> intersect_ray_triangle(const Ray& ray, const Vec3& a, const Vec3& b, const Vec3& c) {
    const Vec3 edge1 = b - a;
    const Vec3 edge2 = c - a;
    const Vec3 p = ray.direction.cross(edge2);
    const float determinant = edge1.dot(p);
    if (!std::isfinite(determinant) || std::fabs(determinant) < 1.0e-12F) return std::nullopt;
    const float inverse = 1.0F / determinant;
    const Vec3 offset = ray.origin - a;
    const float u = offset.dot(p) * inverse;
    if (u < 0.0F || u > 1.0F) return std::nullopt;
    const Vec3 q = offset.cross(edge1);
    const float v = ray.direction.dot(q) * inverse;
    if (v < 0.0F || u + v > 1.0F) return std::nullopt;
    const float distance = edge2.dot(q) * inverse;
    if (!std::isfinite(distance) || distance < 0.0F) return std::nullopt;
    return distance;
}

std::optional<Mat4> invert(const Mat4& matrix) {
    M result{};
    if (!invert_double(to_double(matrix), result)) return std::nullopt;
    Mat4 inverse{};
    for (std::size_t i = 0; i < 16; ++i) {
        inverse.values[i] = static_cast<float>(result[i]);
        if (!std::isfinite(inverse.values[i])) return std::nullopt;
    }
    return inverse;
}

Result<Ray> screen_ray(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                       float viewport_width, float viewport_height) {
    if (!valid_viewport(x_pixels, y_pixels, viewport_width, viewport_height))
        return Result<Ray>::failure(ErrorCode::InvalidArgument, "Pixel position and viewport size must be finite and positive");
    M inverse{};
    if (!invert_double(multiply(to_double(projection), to_double(view)), inverse))
        return Result<Ray>::failure(ErrorCode::InvalidState, "View-projection matrix is not invertible");
    const double ndc_x = 2.0 * static_cast<double>(x_pixels) / static_cast<double>(viewport_width) - 1.0;
    const double ndc_y = 1.0 - 2.0 * static_cast<double>(y_pixels) / static_cast<double>(viewport_height);
    const V4 near_point = transform(inverse, ndc_x, ndc_y, -1.0, 1.0);
    const V4 far_point = transform(inverse, ndc_x, ndc_y, 1.0, 1.0);
    if (std::fabs(near_point.w) < 1.0e-18 || std::fabs(far_point.w) < 1.0e-18)
        return Result<Ray>::failure(ErrorCode::InvalidState, "Unprojection produced a point at infinity");
    const double nx = near_point.x / near_point.w, ny = near_point.y / near_point.w, nz = near_point.z / near_point.w;
    const double fx = far_point.x / far_point.w, fy = far_point.y / far_point.w, fz = far_point.z / far_point.w;
    return Ray::make(Vec3{static_cast<float>(nx), static_cast<float>(ny), static_cast<float>(nz)},
                     Vec3{static_cast<float>(fx - nx), static_cast<float>(fy - ny), static_cast<float>(fz - nz)});
}

Result<Vec3> project_to_screen(const Mat4& view, const Mat4& projection, const Vec3& point,
                               float viewport_width, float viewport_height) {
    if (!point.is_finite() || !valid_viewport(0.0F, 0.0F, viewport_width, viewport_height))
        return Result<Vec3>::failure(ErrorCode::InvalidArgument, "Point must be finite and viewport size positive");
    const V4 clip = transform(multiply(to_double(projection), to_double(view)), static_cast<double>(point.x),
                              static_cast<double>(point.y), static_cast<double>(point.z), 1.0);
    if (!(clip.w > 1.0e-9))
        return Result<Vec3>::failure(ErrorCode::InvalidState, "Point is on or behind the camera plane");
    const double ndc_x = clip.x / clip.w, ndc_y = clip.y / clip.w, ndc_z = clip.z / clip.w;
    const double x = (ndc_x * 0.5 + 0.5) * static_cast<double>(viewport_width);
    const double y = (1.0 - (ndc_y * 0.5 + 0.5)) * static_cast<double>(viewport_height);
    return Result<Vec3>::success(Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(ndc_z)});
}

} // namespace a3d
