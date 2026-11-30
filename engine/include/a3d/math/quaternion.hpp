#pragma once
#include <cmath>
#include "a3d/math/vector3.hpp"

namespace a3d {
struct Quaternion {
    float x{0.0F}, y{0.0F}, z{0.0F}, w{1.0F};
    static constexpr Quaternion identity() { return {}; }

    static Quaternion from_axis_angle(const Vec3& axis,float radians) {
        const Vec3 n=axis.normalized();
        const float half=radians*0.5F, s=std::sin(half);
        return Quaternion{n.x*s,n.y*s,n.z*s,std::cos(half)}.normalized();
    }

    Quaternion operator*(const Quaternion& r) const {
        return {
            w*r.x+x*r.w+y*r.z-z*r.y,
            w*r.y-x*r.z+y*r.w+z*r.x,
            w*r.z+x*r.y-y*r.x+z*r.w,
            w*r.w-x*r.x-y*r.y-z*r.z
        };
    }

    // Euler XYZ: X is applied first, then Y, then Z.
    static Quaternion from_euler_xyz(const Vec3& radians_xyz) {
        const Quaternion qx=from_axis_angle({1,0,0},radians_xyz.x);
        const Quaternion qy=from_axis_angle({0,1,0},radians_xyz.y);
        const Quaternion qz=from_axis_angle({0,0,1},radians_xyz.z);
        return (qz*qy*qx).normalized();
    }

    float length_squared() const { return x*x+y*y+z*z+w*w; }
    Quaternion normalized(float epsilon=1.0e-7F) const {
        const float m=std::sqrt(length_squared());
        if (m<=epsilon) return identity();
        const float i=1.0F/m;
        return {x*i,y*i,z*i,w*i};
    }
    Quaternion conjugate() const { return {-x,-y,-z,w}; }
    Vec3 rotate(const Vec3& v) const {
        const Quaternion q=normalized(), p{v.x,v.y,v.z,0.0F};
        const Quaternion r=q*p*q.conjugate();
        return {r.x,r.y,r.z};
    }
    bool is_finite() const noexcept {
        return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z)&&std::isfinite(w);
    }
};
} // namespace a3d
