#pragma once

#include <algorithm>
#include <cmath>
#include "a3d/core/result.hpp"
#include "a3d/math/matrix4.hpp"

namespace a3d {

// Editor viewport camera. The platform layer maps gestures to orbit, pan and zoom calls.
class OrbitCamera {
public:
    OrbitCamera() = default;

    Vec3 target() const noexcept { return target_; }
    Vec3 position() const noexcept {
        const float yaw = to_radians(yaw_degrees_);
        const float pitch = to_radians(pitch_degrees_);
        const float horizontal = std::cos(pitch);
        return target_ + Vec3{
            std::sin(yaw) * horizontal,
            std::sin(pitch),
            std::cos(yaw) * horizontal
        } * distance_;
    }
    float distance() const noexcept { return distance_; }
    float yaw_degrees() const noexcept { return yaw_degrees_; }
    float pitch_degrees() const noexcept { return pitch_degrees_; }

    Result<void> set_target(Vec3 target) {
        if (!target.is_finite())
            return Result<void>::failure(ErrorCode::InvalidArgument, "Camera target must be finite");
        target_ = target;
        return Result<void>::success();
    }

    Result<void> set_distance(float distance) {
        if (!std::isfinite(distance) || distance <= 0.0F)
            return Result<void>::failure(ErrorCode::InvalidArgument, "Camera distance must be finite and positive");
        distance_ = std::clamp(distance, minimum_distance_, maximum_distance_);
        return Result<void>::success();
    }

    Result<void> set_projection(float vertical_fov_degrees, float near_clip, float far_clip) {
        if (!std::isfinite(vertical_fov_degrees) || vertical_fov_degrees <= 1.0F ||
            vertical_fov_degrees >= 179.0F || !std::isfinite(near_clip) ||
            !std::isfinite(far_clip) || near_clip <= 0.0F || far_clip <= near_clip)
            return Result<void>::failure(ErrorCode::InvalidArgument, "Camera projection parameters are invalid");
        vertical_fov_degrees_ = vertical_fov_degrees;
        near_clip_ = near_clip;
        far_clip_ = far_clip;
        return Result<void>::success();
    }

    void orbit(float delta_x_pixels, float delta_y_pixels,
               float sensitivity_degrees_per_pixel = 0.25F) {
        if (!std::isfinite(delta_x_pixels) || !std::isfinite(delta_y_pixels) ||
            !std::isfinite(sensitivity_degrees_per_pixel) || sensitivity_degrees_per_pixel <= 0.0F)
            return;
        yaw_degrees_ = std::remainder(
            yaw_degrees_ + delta_x_pixels * sensitivity_degrees_per_pixel, 360.0F);
        pitch_degrees_ = std::clamp(
            pitch_degrees_ + delta_y_pixels * sensitivity_degrees_per_pixel, -89.5F, 89.5F);
    }

    void pan(float delta_x_pixels, float delta_y_pixels, float viewport_height_pixels) {
        if (!std::isfinite(delta_x_pixels) || !std::isfinite(delta_y_pixels) ||
            !std::isfinite(viewport_height_pixels) || viewport_height_pixels <= 0.0F)
            return;
        const float half_fov = to_radians(vertical_fov_degrees_) * 0.5F;
        const float units_per_pixel =
            (2.0F * distance_ * std::tan(half_fov)) / viewport_height_pixels;
        const Vec3 forward = (target_ - position()).normalized();
        const Vec3 right = forward.cross({0.0F, 1.0F, 0.0F}).normalized();
        const Vec3 up = right.cross(forward).normalized();
        target_ += right * (-delta_x_pixels * units_per_pixel) +
                   up * (delta_y_pixels * units_per_pixel);
    }

    void zoom(float scroll_steps, float sensitivity = 0.12F) {
        if (!std::isfinite(scroll_steps) || !std::isfinite(sensitivity) || sensitivity <= 0.0F)
            return;
        const float exponent = std::clamp(-scroll_steps * sensitivity, -20.0F, 20.0F);
        distance_ = std::clamp(distance_ * std::exp(exponent), minimum_distance_, maximum_distance_);
    }

    Mat4 view_matrix() const {
        const Vec3 eye = position();
        const Vec3 forward = (target_ - eye).normalized();
        const Vec3 right = forward.cross({0.0F, 1.0F, 0.0F}).normalized();
        const Vec3 up = right.cross(forward).normalized();
        Mat4 view = Mat4::identity();
        view.values[0] = right.x; view.values[1] = up.x; view.values[2] = -forward.x;
        view.values[4] = right.y; view.values[5] = up.y; view.values[6] = -forward.y;
        view.values[8] = right.z; view.values[9] = up.z; view.values[10] = -forward.z;
        view.values[12] = -right.dot(eye);
        view.values[13] = -up.dot(eye);
        view.values[14] = forward.dot(eye);
        return view;
    }

    Result<Mat4> projection_matrix(float aspect_ratio) const {
        if (!std::isfinite(aspect_ratio) || aspect_ratio <= 0.0F)
            return Result<Mat4>::failure(ErrorCode::InvalidArgument,
                                         "Camera aspect ratio must be finite and positive");
        const float f = 1.0F / std::tan(to_radians(vertical_fov_degrees_) * 0.5F);
        Mat4 projection{};
        projection.values[0] = f / aspect_ratio;
        projection.values[5] = f;
        projection.values[10] = (far_clip_ + near_clip_) / (near_clip_ - far_clip_);
        projection.values[11] = -1.0F;
        projection.values[14] = (2.0F * far_clip_ * near_clip_) / (near_clip_ - far_clip_);
        return Result<Mat4>::success(projection);
    }

private:
    static constexpr float to_radians(float degrees) noexcept {
        return degrees * 0.01745329251994329577F;
    }
    static constexpr float minimum_distance_ = 0.05F;
    static constexpr float maximum_distance_ = 100000.0F;
    Vec3 target_{0.0F, 0.0F, 0.0F};
    float yaw_degrees_{0.0F};
    float pitch_degrees_{25.0F};
    float distance_{5.0F};
    float vertical_fov_degrees_{60.0F};
    float near_clip_{0.05F};
    float far_clip_{1000.0F};
};
} // namespace a3d
