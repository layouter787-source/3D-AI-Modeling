#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/editor/command_history.hpp"
#include "a3d/geometry/mesh.hpp"
#include "a3d/math/matrix4.hpp"
#include "a3d/physics/scene_simulation.hpp"
#include "a3d/scene/scene.hpp"

namespace a3d {

enum class EditorTool { Select, Move, Rotate, Scale };
enum class GizmoAxis { None, X, Y, Z };

// One piece of the transform gizmo, drawn like any other mesh (a stretched cube).
struct GizmoDrawItem {
    Mat4 world{Mat4::identity()};
    Vec3 color{1.0F, 1.0F, 1.0F};
};

// Optional starting state for a new entity.
struct NewEntityOptions {
    std::optional<Transform> transform;
    std::optional<RigidBodyComponent> rigid_body;
};

struct EditorDrawItem {
    EntityId entity;
    std::uint64_t mesh_asset{0};
    Mat4 world{Mat4::identity()};
    bool selected{false};
};

// Portable editing state shared by every front end (Android today): selection, undoable edits,
// click picking and the list of things to draw. Platform code only forwards calls to it.
// The Scene must outlive the session, and must only be edited through the session while it is in use.
class EditorSession {
public:
    EditorSession(Scene& scene, MeshBoundsProvider bounds, std::size_t history_capacity = 256);
    EditorSession(const EditorSession&) = delete;
    EditorSession& operator=(const EditorSession&) = delete;

    // Creates a visible mesh entity as one undoable action and selects it. A name that is already
    // taken gets a numeric suffix ("Cube", "Cube.001", ...).
    Result<EntityId> add_mesh_entity(const std::string& base_name, std::uint64_t mesh_asset,
                                     std::uint64_t material_asset = 0, const NewEntityOptions& options = {});
    // Deletes the selected entity and all of its descendants as one undoable action.
    Result<void> delete_selected();
    Result<void> set_transform(EntityId entity, const Transform& transform);
    // Adds, changes or removes (nullopt) a rigid body as one undoable action.
    Result<void> set_rigid_body(EntityId entity, std::optional<RigidBodyComponent> body);

    // ---- Play mode ---------------------------------------------------------------------------
    // Playing runs the physics simulation on the scene. While it runs, editing is refused (add, delete, undo,
    // redo, transform edits, gizmo); selection and picking still work. stop() restores all transforms exactly.
    Result<void> play();
    void stop();
    bool playing() const noexcept { return simulation_.running(); }
    // Advances the simulation by a frame time; no-op returning 0 steps when not playing.
    Result<int> simulate(float frame_seconds);
    std::size_t simulated_body_count() const noexcept { return simulation_.simulated_count(); }
    std::size_t skipped_body_count() const noexcept { return simulation_.skipped_count(); }

    Result<void> undo();
    Result<void> redo();
    bool can_undo() const noexcept { return history_.can_undo(); }
    bool can_redo() const noexcept { return history_.can_redo(); }

    // Selection is not part of the history. A selected entity that gets deleted stops being
    // selected, and becomes selected again if an undo brings the same entity back.
    Result<void> select(EntityId entity);
    void clear_selection() noexcept { selected_ = EntityId{}; }
    EntityId selected() const noexcept;
    bool has_selection() const noexcept { return selected().valid(); }

    // Closest visible mesh under a viewport pixel (oriented bounding box test). A miss returns an invalid id.
    Result<EntityId> pick(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                          float viewport_width, float viewport_height) const;
    // Picks and selects. A miss clears the selection. Returns whether something was hit.
    Result<bool> select_at(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                           float viewport_width, float viewport_height);

    // Visible mesh entities with their world matrices, in scene order.
    std::vector<EditorDrawItem> draw_list() const;

    // ---- Transform gizmo --------------------------------------------------------------------
    // Only the Move tool has a gizmo so far; Rotate and Scale show none. The gizmo sits on the selected
    // entity, keeps a constant size on screen, and moves it along a world axis. While a drag is in
    // progress the entity follows the finger directly; ending the drag records ONE undoable move.
    void set_tool(EditorTool tool);
    EditorTool tool() const noexcept { return tool_; }
    // Empty unless the Move tool is active and something is selected.
    std::vector<GizmoDrawItem> gizmo_draw_list(const Mat4& view) const;
    // Tries to grab a gizmo axis under the pixel. True when a drag started. Axes that point almost
    // along the view direction cannot be dragged meaningfully and are skipped.
    Result<bool> gizmo_begin(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                             float viewport_width, float viewport_height);
    Result<void> gizmo_drag(const Mat4& view, const Mat4& projection, float x_pixels, float y_pixels,
                            float viewport_width, float viewport_height);
    // Commits the drag as a single history entry (nothing is recorded if the entity did not move).
    Result<void> gizmo_end();
    // Puts the entity back where it was when the drag began.
    void gizmo_cancel();
    bool gizmo_dragging() const noexcept { return drag_.has_value(); }
    GizmoAxis gizmo_active_axis() const noexcept { return drag_ ? drag_->axis : GizmoAxis::None; }

    const Scene& scene() const noexcept { return scene_; }

private:
    struct Drag {
        EntityId entity;
        GizmoAxis axis{GizmoAxis::None};
        Vec3 axis_world;
        Vec3 start_world_position;
        float start_parameter{0.0F};
        Transform start_transform;
        std::optional<Mat4> parent_inverse;  // Set when the entity has a parent.
    };

    std::string unique_name(const std::string& base) const;
    Result<void> reject_during_drag() const;

    Scene& scene_;
    MeshBoundsProvider bounds_;
    SceneSimulation simulation_;
    CommandHistory history_;
    EntityId selected_;
    EditorTool tool_{EditorTool::Select};
    std::optional<Drag> drag_;
};

} // namespace a3d
