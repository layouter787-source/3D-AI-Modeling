#pragma once
#include <cmath>
namespace a3d {
struct Vec2 {
    float x{0.0F}, y{0.0F};
    constexpr Vec2() = default;
    constexpr Vec2(float x_value,float y_value):x(x_value),y(y_value){}
    bool is_finite() const noexcept { return std::isfinite(x)&&std::isfinite(y); }
};
} // namespace a3d
