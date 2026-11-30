#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

#include "a3d/camera/orbit_camera.hpp"
#include "a3d/geometry/mesh.hpp"
#include "a3d/runtime/engine.hpp"
#include "a3d/scene/scene.hpp"
#include "gles3_render_device.hpp"

namespace {
constexpr const char* kLogTag = "AIModeling3D";

struct NativeAppState {
    std::mutex mutex;
    std::unique_ptr<a3d::Engine> engine;
    std::unique_ptr<a3d::android::Gles3RenderDevice> renderer;
    std::optional<a3d::GpuMeshHandle> cube_mesh;
    a3d::EntityId cube_entity{};
    a3d::EntityId camera_entity{};
    a3d::OrbitCamera camera;
    std::uint32_t surface_width{0};
    std::uint32_t surface_height{0};
    double elapsed_seconds{0.0};
};
NativeAppState g_state;

void log_error(const char* message) {
    __android_log_print(ANDROID_LOG_ERROR, kLogTag, "%s", message);
}

void initialize_engine_once() {
    if (g_state.engine) return;
    g_state.engine = std::make_unique<a3d::Engine>();
    const auto initialized = g_state.engine->initialize();
    if (!initialized) {
        log_error(initialized.error().message.c_str());
        g_state.engine.reset();
        return;
    }
    const auto started = g_state.engine->start();
    if (!started) {
        log_error(started.error().message.c_str());
        g_state.engine.reset();
        return;
    }

    a3d::Scene* scene = g_state.engine->active_scene();
    if (scene == nullptr) {
        log_error("Engine initialized without an active scene");
        g_state.engine.reset();
        return;
    }
    g_state.cube_entity = scene->create_entity("Preview Cube");
    a3d::Transform cube_transform;
    cube_transform.scale = {1.4F, 1.4F, 1.4F};
    (void)scene->set_local_transform(g_state.cube_entity, cube_transform);
    (void)scene->set_mesh_renderer(g_state.cube_entity, {1, 1, true});

    g_state.camera_entity = scene->create_entity("Editor Camera");
    (void)scene->set_camera(g_state.camera_entity, a3d::CameraComponent{60.0F, 0.05F, 1000.0F, true});
}

void initialize_renderer_on_current_gl_thread() {
    initialize_engine_once();
    if (!g_state.engine) return;

    // A newly created EGL context owns new GPU handles. Recreate the CPU-side backend wrapper.
    g_state.renderer = std::make_unique<a3d::android::Gles3RenderDevice>();
    g_state.cube_mesh.reset();
    const auto renderer_info = g_state.renderer->initialize({});
    if (!renderer_info) {
        log_error(renderer_info.error().message.c_str());
        g_state.renderer.reset();
        return;
    }
    const auto cube = a3d::make_primitive(a3d::PrimitiveType::Cube);
    if (!cube) {
        log_error(cube.error().message.c_str());
        return;
    }
    const auto uploaded = g_state.renderer->upload_mesh(cube.value());
    if (!uploaded) {
        log_error(uploaded.error().message.c_str());
        return;
    }
    g_state.cube_mesh = uploaded.value();
}
} // namespace

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeSurfaceCreated(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    initialize_renderer_on_current_gl_thread();
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeResize(JNIEnv*, jobject, jint width, jint height) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    g_state.surface_width = width > 0 ? static_cast<std::uint32_t>(width) : 0U;
    g_state.surface_height = height > 0 ? static_cast<std::uint32_t>(height) : 0U;
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeFrame(JNIEnv*, jobject, jfloat delta_seconds) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    if (!g_state.engine || !g_state.renderer || !g_state.cube_mesh ||
        g_state.surface_width == 0 || g_state.surface_height == 0) return;

    const double safe_delta = std::isfinite(delta_seconds) && delta_seconds >= 0.0F
        ? static_cast<double>(delta_seconds) : 0.0;
    const auto ticked = g_state.engine->tick(safe_delta);
    if (!ticked) return;
    g_state.elapsed_seconds += std::min(safe_delta, 0.1);

    a3d::Scene* scene = g_state.engine->active_scene();
    if (scene == nullptr) return;
    a3d::Transform cube_transform;
    cube_transform.scale = {1.4F, 1.4F, 1.4F};
    cube_transform.rotation = a3d::Quaternion::from_axis_angle(
        {0.0F, 1.0F, 0.0F}, static_cast<float>(g_state.elapsed_seconds * 0.45));
    (void)scene->set_local_transform(g_state.cube_entity, cube_transform);

    const auto world = scene->world_matrix(g_state.cube_entity);
    const float aspect = static_cast<float>(g_state.surface_width) /
                         static_cast<float>(g_state.surface_height);
    const auto projection = g_state.camera.projection_matrix(aspect);
    if (!world || !projection) return;

    a3d::RenderFramePacket frame;
    frame.width = g_state.surface_width;
    frame.height = g_state.surface_height;
    frame.clear_color = {0.075F, 0.083F, 0.095F};
    frame.camera.view = g_state.camera.view_matrix();
    frame.camera.projection = projection.value();
    frame.draws.push_back({*g_state.cube_mesh, world.value(), {0.68F, 0.74F, 0.84F}});
    const auto rendered = g_state.renderer->render(frame);
    if (!rendered) log_error(rendered.error().message.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeOrbit(JNIEnv*, jobject, jfloat delta_x, jfloat delta_y) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    g_state.camera.orbit(delta_x, delta_y);
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativePan(
    JNIEnv*, jobject, jfloat delta_x, jfloat delta_y, jfloat viewport_height) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    g_state.camera.pan(delta_x, delta_y, viewport_height);
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeZoom(JNIEnv*, jobject, jfloat zoom_steps) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    g_state.camera.zoom(zoom_steps);
}
