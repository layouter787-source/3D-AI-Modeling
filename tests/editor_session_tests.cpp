#include <cmath>
#include <iostream>
#include <string>
#include "a3d/camera/orbit_camera.hpp"
#include "a3d/editor/editor_session.hpp"
#include "a3d/math/geometry.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}

constexpr std::uint64_t kCubeAsset = 1;
constexpr float kWidth = 1600.0F, kHeight = 900.0F;

a3d::MeshBoundsProvider cube_bounds() {
    const a3d::Aabb bounds = a3d::make_primitive(a3d::PrimitiveType::Cube).value().bounds();
    return [bounds](std::uint64_t asset) -> std::optional<a3d::Aabb> {
        if (asset == kCubeAsset) return bounds;
        return std::nullopt;
    };
}

struct View {
    a3d::OrbitCamera camera;
    a3d::Mat4 view{camera.view_matrix()};
    a3d::Mat4 projection{camera.projection_matrix(kWidth / kHeight).value()};
    a3d::Vec3 pixel(const a3d::Vec3& world) const {
        return a3d::project_to_screen(view, projection, world, kWidth, kHeight).value();
    }
    // Returns the entity under the pixel where `world` projects.
    a3d::EntityId pick_at(const a3d::EditorSession& s, const a3d::Vec3& world) const {
        const a3d::Vec3 p = pixel(world);
        return s.pick(view, projection, p.x, p.y, kWidth, kHeight).value();
    }
};

a3d::Transform at(float x, float y, float z) {
    a3d::Transform t;
    t.position = {x, y, z};
    return t;
}
} // namespace

int main() {
    {   // Adding entities
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        check(!session.can_undo() && !session.can_redo() && !session.has_selection(), "New session is empty");
        const auto first = session.add_mesh_entity("Cube", kCubeAsset);
        check(first && scene.find(first.value()) != nullptr, "Add creates an entity");
        const a3d::EntityData* data = scene.find(first.value());
        check(data->name == "Cube" && data->mesh_renderer && data->mesh_renderer->mesh_asset == kCubeAsset && data->mesh_renderer->visible,
              "New entity has a visible mesh renderer");
        check(session.selected() == first.value(), "New entity becomes selected");
        const auto second = session.add_mesh_entity("Cube", kCubeAsset);
        const auto third = session.add_mesh_entity("Cube", kCubeAsset);
        check(second && third && scene.find(second.value())->name == "Cube.001" && scene.find(third.value())->name == "Cube.002",
              "Duplicate names get numeric suffixes");
        check(session.can_undo() && !session.can_redo(), "History flags after adding");

        check(static_cast<bool>(session.undo()) && scene.find(third.value()) == nullptr, "Undo removes the last entity");
        check(!session.has_selection(), "Selection is empty once the selected entity is gone");
        check(session.can_redo(), "Redo is available after undo");
        check(static_cast<bool>(session.redo()) && scene.find(third.value()) != nullptr, "Redo brings back the same handle");
        check(session.selected() == third.value(), "Redo makes the restored entity selected again");
        (void)session.undo();
        const auto replacement = session.add_mesh_entity("Cube", kCubeAsset);
        check(replacement && !session.can_redo(), "A new action discards the redo tail");
        check(scene.entity_count() == 3, "Entity count matches after undo and a new add");
    }
    {   // Deleting
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        check(!session.delete_selected(), "Delete without a selection fails");
        const auto parent = session.add_mesh_entity("Parent", kCubeAsset).value();
        const auto child = session.add_mesh_entity("Child", kCubeAsset).value();
        (void)scene.set_parent(child, parent);
        check(static_cast<bool>(session.select(parent)), "Select an entity directly");
        check(static_cast<bool>(session.delete_selected()), "Delete selected");
        check(scene.find(parent) == nullptr && scene.find(child) == nullptr, "Delete removes the whole subtree");
        check(!session.has_selection(), "Nothing is selected after delete");
        check(static_cast<bool>(session.undo()), "Undo delete");
        check(scene.find(child)->parent == parent && session.selected() == parent, "Undo restores the subtree and reselects the entity");
        check(!session.select(a3d::EntityId{500, 1}), "Selecting a stale handle fails");
    }
    {   // Transform edits go through history
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        const auto e = session.add_mesh_entity("Cube", kCubeAsset).value();
        check(static_cast<bool>(session.set_transform(e, at(3, 0, 0))) && scene.find(e)->transform.position.x == 3.0F, "set_transform applies");
        check(static_cast<bool>(session.undo()) && scene.find(e)->transform.position.x == 0.0F, "set_transform is undoable");
    }
    {   // Picking
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        View v;
        const auto left = session.add_mesh_entity("Left", kCubeAsset).value();
        const auto right = session.add_mesh_entity("Right", kCubeAsset).value();
        (void)session.set_transform(left, at(-2, 0, 0));
        (void)session.set_transform(right, at(2, 0, 0));
        check(v.pick_at(session, {-2, 0, 0}) == left, "Picks the left cube at its pixel");
        check(v.pick_at(session, {2, 0, 0}) == right, "Picks the right cube at its pixel");
        check(!v.pick_at(session, {0, 0, 0}).valid(), "Empty space between cubes is a miss");

        const a3d::Vec3 on_left = v.pixel({-2, 0, 0});
        const auto selected = session.select_at(v.view, v.projection, on_left.x, on_left.y, kWidth, kHeight);
        check(selected && selected.value() && session.selected() == left, "select_at selects what was hit");
        const a3d::Vec3 empty = v.pixel({0, 3, 0});
        const auto missed = session.select_at(v.view, v.projection, empty.x, empty.y, kWidth, kHeight);
        check(missed && !missed.value() && !session.has_selection(), "select_at on empty space clears the selection");

        check(!session.pick(v.view, v.projection, 10, 10, 0, kHeight), "Invalid viewport is an error");
        check(!session.pick(a3d::Mat4{}, v.projection, 10, 10, kWidth, kHeight), "Non-invertible camera is an error");
    }
    {   // Closest hit wins when objects line up along the view axis
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        View v;
        const auto far_cube = session.add_mesh_entity("Far", kCubeAsset).value();
        const auto near_cube = session.add_mesh_entity("Near", kCubeAsset).value();
        (void)session.set_transform(far_cube, at(0, 0, -3));
        (void)session.set_transform(near_cube, at(0, 0, 1.5F));
        check(v.pick_at(session, {0, 0, 0}) == near_cube, "The nearest object along the ray is picked");
        (void)session.undo();  // near cube returns to the origin... still in front of the far one
        check(v.pick_at(session, {0, 0, 0}) == near_cube, "Still picks the nearer one after undoing its move");
    }
    {   // Oriented bounding boxes: rotated and scaled objects
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        View v;
        const auto bar = session.add_mesh_entity("Bar", kCubeAsset).value();
        a3d::Transform t;
        t.scale = {4.0F, 0.2F, 0.2F};  // Long along X
        (void)session.set_transform(bar, t);
        check(v.pick_at(session, {1.8F, 0, 0}) == bar, "A long bar is picked along its length");
        check(!v.pick_at(session, {0, 1.8F, 0}).valid(), "A long bar is not picked above its middle");
        a3d::Transform turned = t;
        turned.rotation = a3d::Quaternion::from_axis_angle({0, 0, 1}, 1.5707964F);  // Now long along Y
        (void)session.set_transform(bar, turned);
        check(v.pick_at(session, {0, 1.8F, 0}) == bar, "After rotating 90 degrees the bar is picked along Y");
        check(!v.pick_at(session, {1.8F, 0, 0}).valid(), "After rotating, its old horizontal extent is a miss");
        a3d::Transform shrunk;
        shrunk.scale = {0.0F, 1.0F, 1.0F};  // Degenerate: zero scale cannot be picked
        (void)session.set_transform(bar, shrunk);
        check(!v.pick_at(session, {0, 0, 0}).valid(), "A zero-scale object is never picked");
    }
    {   // Parent transforms apply to children when picking
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        View v;
        const auto parent = session.add_mesh_entity("Parent", kCubeAsset).value();
        const auto child = session.add_mesh_entity("Child", kCubeAsset).value();
        (void)scene.set_parent(child, parent);
        (void)session.set_transform(parent, at(0, 0, 0));
        (void)scene.set_mesh_renderer(parent, {kCubeAsset, 0, false});  // Parent hidden
        (void)session.set_transform(child, at(2, 0, 0));
        a3d::Transform moved_parent = at(0, 2, 0);
        (void)scene.set_local_transform(parent, moved_parent);
        check(v.pick_at(session, {2, 2, 0}) == child, "A child is picked at its world position");
        check(!v.pick_at(session, {0, 2, 0}).valid(), "A hidden parent is not pickable");
    }
    {   // Hidden meshes and unknown assets
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        View v;
        const auto hidden = session.add_mesh_entity("Hidden", kCubeAsset).value();
        (void)scene.set_mesh_renderer(hidden, {kCubeAsset, 0, false});
        check(!v.pick_at(session, {0, 0, 0}).valid(), "An invisible mesh is not picked");
        check(session.draw_list().empty(), "An invisible mesh is not drawn");
        const auto unknown = session.add_mesh_entity("Unknown", 99).value();
        check(!v.pick_at(session, {0, 0, 0}).valid(), "A mesh with unknown bounds is not picked");
        check(session.draw_list().size() == 1 && session.draw_list()[0].entity == unknown, "Unknown meshes are still in the draw list");
        a3d::EditorSession no_bounds(scene, nullptr);
        check(!v.pick_at(no_bounds, {0, 0, 0}).valid(), "A session without a bounds provider picks nothing");
    }
    {   // Draw list
        a3d::Scene scene("S");
        a3d::EditorSession session(scene, cube_bounds());
        const auto a = session.add_mesh_entity("A", kCubeAsset).value();
        const auto b = session.add_mesh_entity("B", kCubeAsset).value();
        (void)session.set_transform(a, at(5, 0, 0));
        const auto draws = session.draw_list();
        check(draws.size() == 2, "Draw list has every visible mesh");
        check(draws[0].entity == a && !draws[0].selected && draws[1].entity == b && draws[1].selected, "Draw list marks only the selected entity");
        check(draws[0].world.values[12] == 5.0F && draws[0].mesh_asset == kCubeAsset, "Draw list carries world matrices and assets");
    }
    return failures == 0 ? 0 : 1;
}
