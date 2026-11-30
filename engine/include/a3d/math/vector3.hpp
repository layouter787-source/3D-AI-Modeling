#pragma once
#include <cmath>

namespace a3d {
struct Vec3 {
    float x{0.0F}, y{0.0F}, z{0.0F};
    constexpr Vec3() = default;
    constexpr Vec3(float x_value, float y_value, float z_value) : x(x_value), y(y_value), z(z_value) {}

    static constexpr Vec3 zero() { return {0.0F, 0.0F, 0.0F}; }
    static constexpr Vec3 one() { return {1.0F, 1.0F, 1.0F}; }
    constexpr Vec3 operator+(const Vec3& r) const { return {x+r.x, y+r.y, z+r.z}; }
    constexpr Vec3 operator-(const Vec3& r) const { return {x-r.x, y-r.y, z-r.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float s) const { return {x*s, y*s, z*s}; }
    constexpr Vec3 operator/(float s) const { return {x/s, y/s, z/s}; }
    Vec3& operator+=(const Vec3& r) { x+=r.x; y+=r.y; z+=r.z; return *this; }
    constexpr float dot(const Vec3& r) const { return x*r.x + y*r.y + z*r.z; }
    constexpr Vec3 cross(const Vec3& r) const {
        return {y*r.z-z*r.y, z*r.x-x*r.z, x*r.y-y*r.x};
    }
    float length_squared() const { return dot(*this); }
    float length() const { return std::sqrt(length_squared()); }
    Vec3 normalized(float epsilon=1.0e-7F) const {
        const float magnitude=length();
        return magnitude>epsilon ? (*this/magnitude) : Vec3::zero();
    }
    bool is_finite() const noexcept { return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z); }
    bool nearly_equal(const Vec3& r,float e=1.0e-5F) const {
        return std::fabs(x-r.x)<=e && std::fabs(y-r.y)<=e && std::fabs(z-r.z)<=e;
    }
};
constexpr Vec3 operator*(float s,const Vec3& v) { return v*s; }
} // namespace a3d
