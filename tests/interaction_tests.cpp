#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include "a3d/camera/orbit_camera.hpp"
#include "a3d/input/input_queue.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}
bool near(float a, float b, float tolerance = 1.0e-4F) {
    return std::fabs(a - b) <= tolerance;
}
}

int main() {
    a3d::InputQueue queue(2);
    const auto first = queue.push(a3d::PointerInput{
        a3d::PointerAction::Down, 7, {40.0F, 80.0F}, {0.0F, 0.0F}, 0.75F, true}, 100);
    const auto second = queue.push(a3d::ScrollInput{{0.0F, 1.0F}}, 110);
    check(static_cast<bool>(first) && first.value() == 1, "Input queue assigns a monotonic event sequence");
    check(static_cast<bool>(second) && second.value() == 2, "Input queue accepts heterogeneous event types");
    check(!queue.push(a3d::KeyInput{4, 0, true, false}, 120), "Input queue rejects overflow instead of silently dropping input");
    const auto drained = queue.drain(1);
    check(drained.size() == 1 && queue.size() == 1, "Engine can drain a bounded number of input events");
    const auto rest = queue.drain();
    check(rest.size() == 1 && rest[0].sequence == 2, "Input queue preserves event order");
    check(!queue.push(a3d::PointerInput{a3d::PointerAction::Move, 7,
          {std::numeric_limits<float>::quiet_NaN(), 0.0F}, {}, 1.0F, true}, 130),
          "Input queue rejects non-finite pointer coordinates");
    check(!queue.push(a3d::PointerInput{a3d::PointerAction::Move, 7,
          {1.0F, 2.0F}, {}, 2.0F, true}, 140), "Input queue validates pen pressure range");

    a3d::OrbitCamera camera;
    check(camera.position().is_finite(), "Orbit camera starts with a finite position");
    check(!camera.set_target({std::numeric_limits<float>::infinity(), 0.0F, 0.0F}),
          "Orbit camera rejects non-finite targets");
    const a3d::Vec3 before_orbit = camera.position();
    camera.orbit(100.0F, 30.0F);
    check(!camera.position().nearly_equal(before_orbit), "Orbit gesture updates camera position");
    camera.orbit(0.0F, 100000.0F);
    check(camera.pitch_degrees() <= 89.5F && camera.pitch_degrees() >= -89.5F,
          "Orbit camera clamps pitch before the vertical singularity");
    const float before_pan = camera.target().x;
    camera.pan(80.0F, -20.0F, 900.0F);
    check(!near(camera.target().x, before_pan), "Pan gesture moves the camera target in view space");
    const float before_zoom = camera.distance();
    camera.zoom(3.0F);
    check(camera.distance() < before_zoom, "Positive scroll zooms toward the target");
    camera.zoom(100000.0F);
    check(camera.distance() >= 0.05F, "Zoom enforces a positive minimum camera distance");

    const auto projection = camera.projection_matrix(16.0F / 9.0F);
    check(static_cast<bool>(projection) && near(projection.value().values[11], -1.0F),
          "Orbit camera generates a perspective projection matrix");
    check(!camera.projection_matrix(0.0F), "Projection rejects zero viewport aspect ratio");
    const a3d::Vec3 eye_in_view = camera.view_matrix().transform_point(camera.position());
    check(eye_in_view.nearly_equal({0.0F, 0.0F, 0.0F}), "View matrix maps camera position to the origin");

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
