#pragma once
#include "a3d/math/matrix4.hpp"

namespace a3d {
struct Transform {
    Vec3 position{Vec3::zero()};
    Quaternion rotation{Quaternion::identity()};
    Vec3 scale{Vec3::one()};
    Mat4 local_matrix() const {
        return Mat4::translation(position)*Mat4::rotation(rotation)*Mat4::scale(scale);
    }
    bool is_valid() const noexcept {
        return position.is_finite()&&rotation.is_finite()&&scale.is_finite();
    }
};
} // namespace a3d
