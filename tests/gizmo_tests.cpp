#include <cmath>
#include <iostream>
#include "a3d/camera/orbit_camera.hpp"
#include "a3d/editor/editor_session.hpp"
#include "a3d/math/geometry.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}
bool near(float a, float b, float e = 1.0e-2F) { return std::fabs(a - b) <= e; }

constexpr std::uint64_t kCubeAsset = 1;
constexpr float kWidth = 1600.0F, kHeight = 900.0F;
constexpr float kGizmoLength = 0.3F;  // Gizmo length as a fraction of camera distance (see editor_session.cpp).

a3d::MeshBoundsProvider cube_bounds() {
    const a3d::Aabb bounds = a3d::make_primitive(a3d::PrimitiveType::Cube).value().bounds();
    return [bounds](std::uint64_t asset) -> std::optional<a3d::Aabb> {
        if (asset == kCubeAsset) return bounds;
        return std::nullopt;
    };
}

struct View {
    a3d::Mat4 view;
    a3d::Mat4 projection;
    a3d::Vec3 eye;
    explicit View(const a3d::OrbitCamera& camera)
        : view(camera.view_matrix()), projection(camera.projection_matrix(kWidth / kHeight).value()),
          eye(camera.position()) {}
    View(const a3d::Mat4& custom_view, const a3d::Vec3& custom_eye, const a3d::OrbitCamera& camera)
        : view(custom_view), projection(camera.projection_matrix(kWidth / kHeight).value()), eye(custom_eye) {}
    a3d::Vec3 pixel(const a3d::Vec3& world) const {
        return a3d::project_to_screen(view, projection, world, kWidth, kHeight).value();
    }
    float distance_to(const a3d::Vec3& p) const { return (p - eye).length(); }
    bool begin(a3d::EditorSession& s, const a3d::Vec3& world) const {
        const a3d::Vec3 p = pixel(world);
        const auto r = s.gizmo_begin(view, projection, p.x, p.y, kWidth, kHeight);
        return r && r.value();
    }
    bool drag(a3d::EditorSession& s, const a3d::Vec3& world) const {
        const a3d::Vec3 p = pixel(world);
        return static_cast<bool>(s.gizmo_drag(view, projection, p.x, p.y, kWidth, kHeight));
    }
};

// A session with one selected cube at the origin and the Move tool active.
struct Fixture {
    a3d::Scene scene{"S"};
    a3d::EditorSession session{scene, cube_bounds()};
    a3d::EntityId cube;
    Fixture() {
        cube = session.add_mesh_entity("Cube", kCubeAsset).value();
        session.set_tool(a3d::EditorTool::Move);
    }
};
} // namespace

int main() {
    const a3d::OrbitCamera camera;
    const View v(camera);
    const float length = kGizmoLength * v.distance_to({0, 0, 0});

    {   // Visibility rules
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        check(session.gizmo_draw_list(v.view).empty(), "No gizmo without a selection");
        (void)session.add_mesh_entity("Cube", kCubeAsset);
        check(session.tool() == a3d::EditorTool::Select && session.gizmo_draw_list(v.view).empty(), "No gizmo with the Select tool");
        session.set_tool(a3d::EditorTool::Rotate);
        check(session.gizmo_draw_list(v.view).empty(), "Rotate has no gizmo yet");
        session.set_tool(a3d::EditorTool::Move);
        check(session.gizmo_draw_list(v.view).size() == 6, "Move shows three shafts and three tips");
        session.clear_selection();
        check(session.gizmo_draw_list(v.view).empty(), "Gizmo disappears when the selection is cleared");
        check(session.gizmo_draw_list(a3d::Mat4{}).empty(), "No gizmo for a non-invertible view");
    }
    {   // Grabbing axes
        Fixture f;
        check(v.begin(f.session, {length * 0.5F, 0, 0}) && f.session.gizmo_active_axis() == a3d::GizmoAxis::X, "Grabs the X axis on its shaft");
        f.session.gizmo_cancel();
        check(v.begin(f.session, {0, length * 0.5F, 0}) && f.session.gizmo_active_axis() == a3d::GizmoAxis::Y, "Grabs the Y axis on its shaft");
        f.session.gizmo_cancel();
        check(v.begin(f.session, {length, 0, 0}) && f.session.gizmo_active_axis() == a3d::GizmoAxis::X, "Grabs an axis at its tip");
        f.session.gizmo_cancel();
        check(!v.begin(f.session, {-3, 2, 0}) && !f.session.gizmo_dragging(), "Empty space grabs nothing");
        check(!v.begin(f.session, {length * 1.6F, 0, 0}), "Beyond the tip grabs nothing");
        check(!f.session.gizmo_begin(v.view, v.projection, 10, 10, 0, kHeight), "Invalid viewport is an error");
    }
    {   // Dragging along X moves by the right amount and records a single undo step
        Fixture f;
        const float grab_x = length * 0.5F;
        check(v.begin(f.session, {grab_x, 0, 0}), "Begin on X");
        check(v.drag(f.session, {grab_x, 0, 0}) && near(f.scene.find(f.cube)->transform.position.x, 0.0F, 1.0e-3F),
              "Grabbing mid-shaft does not make the object jump");
        check(v.drag(f.session, {grab_x + 1.0F, 0, 0}), "Drag one unit along X");
        const a3d::Vec3 live = f.scene.find(f.cube)->transform.position;
        check(near(live.x, 1.0F) && live.y == 0.0F && live.z == 0.0F, "The object moved one unit on X only");
        check(f.session.gizmo_dragging() && f.session.gizmo_end(), "End the drag");
        check(!f.session.gizmo_dragging() && near(f.scene.find(f.cube)->transform.position.x, 1.0F), "The move is kept after the drag");
        check(static_cast<bool>(f.session.undo()) && f.scene.find(f.cube)->transform.position.x == 0.0F, "One undo returns to the exact start");
        check(static_cast<bool>(f.session.redo()) && near(f.scene.find(f.cube)->transform.position.x, 1.0F), "Redo restores the moved position");
        check(static_cast<bool>(f.session.undo()) && static_cast<bool>(f.session.undo()) && f.scene.find(f.cube) == nullptr,
              "Undo, undo removes the cube: the whole drag was exactly one step");
    }
    {   // Many intermediate updates still make one history entry
        Fixture f;
        (void)v.begin(f.session, {length * 0.5F, 0, 0});
        for (int i = 1; i <= 20; ++i) (void)v.drag(f.session, {length * 0.5F + 0.05F * static_cast<float>(i), 0, 0});
        (void)f.session.gizmo_end();
        check(near(f.scene.find(f.cube)->transform.position.x, 1.0F), "Twenty drag updates end at the last position");
        (void)f.session.undo();
        check(f.scene.find(f.cube) != nullptr && f.scene.find(f.cube)->transform.position.x == 0.0F, "A single undo reverts all twenty updates");
    }
    {   // Y axis, negative direction
        Fixture f;
        (void)v.begin(f.session, {0, length * 0.5F, 0});
        (void)v.drag(f.session, {0, length * 0.5F - 1.5F, 0});
        (void)f.session.gizmo_end();
        const a3d::Vec3 p = f.scene.find(f.cube)->transform.position;
        check(near(p.y, -1.5F) && p.x == 0.0F && p.z == 0.0F, "Dragging down the Y axis moves by -1.5 on Y only");
    }
    {   // Cancel, no-op drags and tool changes
        Fixture f;
        (void)v.begin(f.session, {length * 0.5F, 0, 0});
        (void)v.drag(f.session, {length * 0.5F + 2.0F, 0, 0});
        f.session.gizmo_cancel();
        check(!f.session.gizmo_dragging() && f.scene.find(f.cube)->transform.position.x == 0.0F, "Cancel restores the start position");

        (void)v.begin(f.session, {length * 0.5F, 0, 0});
        check(static_cast<bool>(f.session.gizmo_end()), "A drag without movement ends cleanly");
        (void)f.session.undo();
        check(f.scene.find(f.cube) == nullptr, "A drag without movement records no history entry");
    }
    {   // Changing tool during a drag cancels it
        Fixture f;
        (void)v.begin(f.session, {length * 0.5F, 0, 0});
        (void)v.drag(f.session, {length * 0.5F + 1.0F, 0, 0});
        f.session.set_tool(a3d::EditorTool::Select);
        check(!f.session.gizmo_dragging() && f.scene.find(f.cube)->transform.position.x == 0.0F, "Switching tool mid-drag cancels and restores");
    }
    {   // Other edits are refused during a drag
        Fixture f;
        (void)v.begin(f.session, {length * 0.5F, 0, 0});
        check(!f.session.undo() && !f.session.redo(), "Undo and redo are refused during a drag");
        check(!f.session.delete_selected(), "Delete is refused during a drag");
        check(!f.session.add_mesh_entity("X", kCubeAsset), "Add is refused during a drag");
        check(!f.session.set_transform(f.cube, a3d::Transform{}), "set_transform is refused during a drag");
        const a3d::Vec3 p = v.pixel({length * 0.5F, 0, 0});
        check(!f.session.gizmo_begin(v.view, v.projection, p.x, p.y, kWidth, kHeight), "A second drag cannot start");
        f.session.gizmo_cancel();
        check(static_cast<bool>(f.session.undo()), "Edits work again after the drag ends");
    }
    {   // Misuse
        Fixture f;
        check(!f.session.gizmo_end(), "Ending without a drag is an error");
        const a3d::Vec3 p = v.pixel({1, 0, 0});
        check(!f.session.gizmo_drag(v.view, v.projection, p.x, p.y, kWidth, kHeight), "Dragging without a drag is an error");
        f.session.gizmo_cancel();
        check(!f.session.gizmo_dragging(), "Cancel without a drag is harmless");
    }
    {   // The dragged entity disappears mid-drag
        Fixture f;
        (void)v.begin(f.session, {length * 0.5F, 0, 0});
        (void)f.scene.destroy_entity(f.cube);
        check(!v.drag(f.session, {1, 0, 0}) && !f.session.gizmo_dragging(), "A vanished entity ends the drag with an error");
    }
    {   // Axis pointing along the view cannot be grabbed
        a3d::OrbitCamera straight;
        const View along(a3d::Mat4::translation({0, 0, -5}), {0, 0, 5}, straight);  // Looking down -Z at the origin
        Fixture f;
        const a3d::Vec3 center = along.pixel({0, 0, 0});
        const auto result = f.session.gizmo_begin(along.view, along.projection, center.x, center.y, kWidth, kHeight);
        check(result && f.session.gizmo_active_axis() != a3d::GizmoAxis::Z, "An axis along the view direction is never grabbed");
        f.session.gizmo_cancel();
        const float along_length = kGizmoLength * along.distance_to({0, 0, 0});
        check(along.begin(f.session, {along_length * 0.5F, 0, 0}) && f.session.gizmo_active_axis() == a3d::GizmoAxis::X,
              "Axes across the view remain usable from that same view");
    }
    {   // Parent transform: world movement converted to local
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        const auto parent = session.add_mesh_entity("Parent", kCubeAsset).value();
        const auto child = session.add_mesh_entity("Child", kCubeAsset).value();
        (void)scene.set_parent(child, parent);
        a3d::Transform pt; pt.position = {1, 0, 0}; pt.scale = {2, 2, 2};
        (void)scene.set_local_transform(parent, pt);
        a3d::Transform ct; ct.position = {1, 0, 0};
        (void)scene.set_local_transform(child, ct);  // World x = 1 + 2 * 1 = 3
        (void)session.select(child);
        session.set_tool(a3d::EditorTool::Move);
        const a3d::Vec3 anchor{3, 0, 0};
        const float child_length = kGizmoLength * v.distance_to(anchor);
        check(v.begin(session, {anchor.x + child_length * 0.5F, 0, 0}), "Grabs the gizmo of a child entity at its world position");
        (void)v.drag(session, {anchor.x + child_length * 0.5F + 1.0F, 0, 0});
        (void)session.gizmo_end();
        const auto world = scene.world_matrix(child).value();
        check(near(world.values[12], 4.0F), "The child moved one WORLD unit");
        check(near(scene.find(child)->transform.position.x, 1.5F), "Its local position was converted through the parent scale (1 -> 1.5)");
        (void)session.undo();
        check(scene.find(child)->transform.position.x == 1.0F, "Undo restores the original local position");
    }
    {   // Constant on-screen size: gizmo grows with camera distance
        a3d::OrbitCamera cam;
        const View near_view(a3d::Mat4::translation({0, 0, -5}), {0, 0, 5}, cam);
        const View far_view(a3d::Mat4::translation({0, 0, -10}), {0, 0, 10}, cam);
        Fixture f;
        const float near_length = f.session.gizmo_draw_list(near_view.view)[0].world.values[0];
        const float far_length = f.session.gizmo_draw_list(far_view.view)[0].world.values[0];
        check(near(far_length / near_length, 2.0F, 1.0e-3F), "Gizmo size scales with camera distance");
    }
    return failures == 0 ? 0 : 1;
}
