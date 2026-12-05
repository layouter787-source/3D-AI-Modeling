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
#include "a3d/scene/scene.hpp"

namespace a3d {

// Returns the local-space bounds of a mesh asset, or nullopt when the asset is unknown.
using MeshBoundsProvider = std::function<std::optional<Aabb>(std::uint64_t mesh_asset)>;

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
                                     std::uint64_t material_asset = 0);
    // Deletes the selected entity and all of its descendants as one undoable action.
    Result<void> delete_selected();
    Result<void> set_transform(EntityId entity, const Transform& transform);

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

    const Scene& scene() const noexcept { return scene_; }

private:
    std::string unique_name(const std::string& base) const;

    Scene& scene_;
    MeshBoundsProvider bounds_;
    CommandHistory history_;
    EntityId selected_;
};

} // namespace a3d
