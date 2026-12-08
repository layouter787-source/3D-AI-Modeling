#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>

#include "a3d/camera/orbit_camera.hpp"
#include "a3d/editor/editor_session.hpp"
#include "a3d/geometry/mesh.hpp"
#include "a3d/runtime/engine.hpp"
#include "a3d/scene/scene.hpp"
#include "gles3_render_device.hpp"

namespace {
constexpr const char* kLogTag = "AIModeling3D";
constexpr std::uint64_t kCubeAsset = 1;
constexpr a3d::Vec3 kObjectColor{0.68F, 0.74F, 0.84F};
constexpr a3d::Vec3 kSelectedColor{0.43F, 0.66F, 1.0F};

// Bit flags returned by nativeEditorStatus; the Kotlin side decodes the same layout.
constexpr jint kStatusCanUndo = 1 << 0;
constexpr jint kStatusCanRedo = 1 << 1;
constexpr jint kStatusHasSelection = 1 << 2;

struct NativeAppState {
    std::mutex mutex;
    std::unique_ptr<a3d::Engine> engine;
    // Declared after the engine: it references the engine's scene and must be destroyed first.
    std::unique_ptr<a3d::EditorSession> session;
    std::unique_ptr<a3d::android::Gles3RenderDevice> renderer;
    std::optional<a3d::GpuMeshHandle> cube_mesh;
    a3d::OrbitCamera camera;
    std::uint32_t surface_width{0};
    std::uint32_t surface_height{0};
};
NativeAppState g_state;

void log_error(const char* message) {
    __android_log_print(ANDROID_LOG_ERROR, kLogTag, "%s", message);
}

// Exceptions must never cross the JNI boundary: turn them into a logged failure and a fallback value.
template <typename Fn, typename Fallback>
auto guarded(Fn&& fn, Fallback fallback) -> decltype(fn()) {
    try {
        return fn();
    } catch (const std::exception& error) {
        log_error(error.what());
    } catch (...) {
        log_error("Unknown native exception");
    }
    return static_cast<decltype(fn())>(fallback);
}

template <typename Fn>
void guarded_void(Fn&& fn) {
    try {
        fn();
    } catch (const std::exception& error) {
        log_error(error.what());
    } catch (...) {
        log_error("Unknown native exception");
    }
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
    // The starting scene is built directly, so it is not part of the undo history.
    const a3d::EntityId cube = scene->create_entity("Cube");
    a3d::Transform cube_transform;
    cube_transform.scale = {1.4F, 1.4F, 1.4F};
    (void)scene->set_local_transform(cube, cube_transform);
    (void)scene->set_mesh_renderer(cube, {kCubeAsset, 1, true});
    const a3d::EntityId camera = scene->create_entity("Editor Camera");
    (void)scene->set_camera(camera, a3d::CameraComponent{60.0F, 0.05F, 1000.0F, true});

    const auto cube_mesh = a3d::make_primitive(a3d::PrimitiveType::Cube);
    if (!cube_mesh) {
        log_error(cube_mesh.error().message.c_str());
        g_state.engine.reset();
        return;
    }
    const a3d::Aabb cube_bounds = cube_mesh.value().bounds();
    g_state.session = std::make_unique<a3d::EditorSession>(
        *scene, [cube_bounds](std::uint64_t asset) -> std::optional<a3d::Aabb> {
            if (asset == kCubeAsset) return cube_bounds;
            return std::nullopt;
        });
}

void initialize_renderer_on_current_gl_thread() {
    initialize_engine_once();
    if (!g_state.engine) return;

    // A newly created EGL context owns new GPU handles. Rebuild the GPU side from the CPU-side
    // scene, which is kept across context loss.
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

float surface_aspect() {
    return static_cast<float>(g_state.surface_width) / static_cast<float>(g_state.surface_height);
}

jboolean to_jboolean(bool value) { return value ? JNI_TRUE : JNI_FALSE; }

// Camera matrices for the current surface; false while the surface has no size yet.
bool current_camera(a3d::Mat4& view, a3d::Mat4& projection) {
    if (g_state.surface_width == 0 || g_state.surface_height == 0) return false;
    const auto projected = g_state.camera.projection_matrix(surface_aspect());
    if (!projected) return false;
    view = g_state.camera.view_matrix();
    projection = projected.value();
    return true;
}

// Runs an editing action under the lock; true when it succeeded.
template <typename Action>
jboolean run_edit(Action&& action) {
    return guarded([&]() -> jboolean {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (!g_state.session) return JNI_FALSE;
        const auto result = action(*g_state.session);
        if (!result) {
            log_error(result.error().message.c_str());
            return JNI_FALSE;
        }
        return JNI_TRUE;
    }, JNI_FALSE);
}
} // namespace

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeSurfaceCreated(JNIEnv*, jobject) {
    guarded_void([]() {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        initialize_renderer_on_current_gl_thread();
    });
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeResize(JNIEnv*, jobject, jint width, jint height) {
    std::lock_guard<std::mutex> lock(g_state.mutex);
    g_state.surface_width = width > 0 ? static_cast<std::uint32_t>(width) : 0U;
    g_state.surface_height = height > 0 ? static_cast<std::uint32_t>(height) : 0U;
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeFrame(JNIEnv*, jobject, jfloat delta_seconds) {
    guarded_void([&]() {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (!g_state.engine || !g_state.session || !g_state.renderer || !g_state.cube_mesh ||
            g_state.surface_width == 0 || g_state.surface_height == 0) return;

        const double safe_delta = std::isfinite(delta_seconds) && delta_seconds >= 0.0F
            ? static_cast<double>(delta_seconds) : 0.0;
        if (!g_state.engine->tick(safe_delta)) return;

        const auto projection = g_state.camera.projection_matrix(surface_aspect());
        if (!projection) return;

        a3d::RenderFramePacket frame;
        frame.width = g_state.surface_width;
        frame.height = g_state.surface_height;
        frame.clear_color = {0.075F, 0.083F, 0.095F};
        frame.camera.view = g_state.camera.view_matrix();
        frame.camera.projection = projection.value();
        for (const a3d::EditorDrawItem& item : g_state.session->draw_list()) {
            if (item.mesh_asset != kCubeAsset) continue;  // Only the cube mesh is uploaded for now.
            frame.draws.push_back({*g_state.cube_mesh, item.world, item.selected ? kSelectedColor : kObjectColor});
        }
        // The gizmo is made of stretched cubes, drawn after the scene objects.
        for (const a3d::GizmoDrawItem& item : g_state.session->gizmo_draw_list(frame.camera.view))
            frame.draws.push_back({*g_state.cube_mesh, item.world, item.color});
        const auto rendered = g_state.renderer->render(frame);
        if (!rendered) log_error(rendered.error().message.c_str());
    });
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

// ---- Editing ---------------------------------------------------------------------------------

extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeAddCube(JNIEnv*, jobject) {
    return run_edit([](a3d::EditorSession& session) {
        const auto added = session.add_mesh_entity("Cube", kCubeAsset, 1);
        return added ? a3d::Result<void>::success()
                     : a3d::Result<void>::failure(added.error().code, added.error().message);
    });
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeDeleteSelected(JNIEnv*, jobject) {
    return run_edit([](a3d::EditorSession& session) { return session.delete_selected(); });
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeUndo(JNIEnv*, jobject) {
    return run_edit([](a3d::EditorSession& session) { return session.undo(); });
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeRedo(JNIEnv*, jobject) {
    return run_edit([](a3d::EditorSession& session) { return session.redo(); });
}

// Selects the object under a viewport pixel (a miss clears the selection). True when something was hit.
extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativePick(JNIEnv*, jobject, jfloat x_pixels, jfloat y_pixels) {
    return guarded([&]() -> jboolean {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (!g_state.session || g_state.surface_width == 0 || g_state.surface_height == 0) return JNI_FALSE;
        const auto projection = g_state.camera.projection_matrix(surface_aspect());
        if (!projection) return JNI_FALSE;
        const auto hit = g_state.session->select_at(
            g_state.camera.view_matrix(), projection.value(), x_pixels, y_pixels,
            static_cast<float>(g_state.surface_width), static_cast<float>(g_state.surface_height));
        if (!hit) {
            log_error(hit.error().message.c_str());
            return JNI_FALSE;
        }
        return to_jboolean(hit.value());
    }, JNI_FALSE);
}

// ---- Tools and gizmo -------------------------------------------------------------------------

// tool: 0 select, 1 move, 2 rotate, 3 scale (the order of the Kotlin EditorTool enum).
extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeSetTool(JNIEnv*, jobject, jint tool) {
    return guarded([&]() -> jboolean {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (!g_state.session || tool < 0 || tool > 3) return JNI_FALSE;
        g_state.session->set_tool(static_cast<a3d::EditorTool>(tool));
        return JNI_TRUE;
    }, JNI_FALSE);
}

// Tries to grab a gizmo axis under the pixel. True when a drag started.
extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeGizmoBegin(JNIEnv*, jobject, jfloat x_pixels, jfloat y_pixels) {
    return guarded([&]() -> jboolean {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        a3d::Mat4 view, projection;
        if (!g_state.session || !current_camera(view, projection)) return JNI_FALSE;
        const auto grabbed = g_state.session->gizmo_begin(
            view, projection, x_pixels, y_pixels,
            static_cast<float>(g_state.surface_width), static_cast<float>(g_state.surface_height));
        if (!grabbed) {
            log_error(grabbed.error().message.c_str());
            return JNI_FALSE;
        }
        return to_jboolean(grabbed.value());
    }, JNI_FALSE);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeGizmoDrag(JNIEnv*, jobject, jfloat x_pixels, jfloat y_pixels) {
    return guarded([&]() -> jboolean {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        a3d::Mat4 view, projection;
        if (!g_state.session || !current_camera(view, projection)) return JNI_FALSE;
        const auto dragged = g_state.session->gizmo_drag(
            view, projection, x_pixels, y_pixels,
            static_cast<float>(g_state.surface_width), static_cast<float>(g_state.surface_height));
        if (!dragged) {
            log_error(dragged.error().message.c_str());
            return JNI_FALSE;
        }
        return JNI_TRUE;
    }, JNI_FALSE);
}

// Commits the drag as one undoable move.
extern "C" JNIEXPORT jboolean JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeGizmoEnd(JNIEnv*, jobject) {
    return run_edit([](a3d::EditorSession& session) { return session.gizmo_end(); });
}

extern "C" JNIEXPORT void JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeGizmoCancel(JNIEnv*, jobject) {
    guarded_void([]() {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (g_state.session) g_state.session->gizmo_cancel();
    });
}

extern "C" JNIEXPORT jint JNICALL
Java_com_layouter_aimodeling_NativeBridge_nativeEditorStatus(JNIEnv*, jobject) {
    return guarded([]() -> jint {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (!g_state.session) return 0;
        jint status = 0;
        if (g_state.session->can_undo()) status |= kStatusCanUndo;
        if (g_state.session->can_redo()) status |= kStatusCanRedo;
        if (g_state.session->has_selection()) status |= kStatusHasSelection;
        return status;
    }, 0);
}
