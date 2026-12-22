#pragma once
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/editor/command_history.hpp"
#include "a3d/scene/scene.hpp"

// Concrete, reversible scene edits for CommandHistory.
// Every command holds a Scene reference: the Scene must outlive the commands and must only be
// changed through the history while commands are queued. Undo restores entities under their
// original handles, so commands later in the history keep pointing at valid entities.
namespace a3d {

class SetTransformCommand final : public EditCommand {
public:
    SetTransformCommand(Scene& scene, EntityId entity, Transform value);
    const char* name() const noexcept override { return "Set Transform"; }
    Result<void> apply() override;
    Result<void> undo() override;
private:
    Scene& scene_;
    EntityId entity_;
    Transform value_, previous_, applied_;
    bool applied_valid_{false};
};

class RenameEntityCommand final : public EditCommand {
public:
    RenameEntityCommand(Scene& scene, EntityId entity, std::string name);
    const char* name() const noexcept override { return "Rename Entity"; }
    Result<void> apply() override;
    Result<void> undo() override;
private:
    Scene& scene_;
    EntityId entity_;
    std::string name_, previous_;
    bool captured_{false};
};

class CreateEntityCommand final : public EditCommand {
public:
    CreateEntityCommand(Scene& scene, std::string name, EntityId parent = {});
    const char* name() const noexcept override { return "Create Entity"; }
    Result<void> apply() override;
    Result<void> undo() override;
    // Optional: the new entity starts with this mesh renderer. Call before the command is executed.
    void set_initial_mesh_renderer(MeshRendererComponent component) { initial_mesh_ = component; }
    // Optional: the new entity starts with this rigid body and local transform. Call before executing.
    void set_initial_rigid_body(RigidBodyComponent component) { initial_rigid_body_ = component; }
    void set_initial_transform(const Transform& transform) { initial_transform_ = transform; }
    // Valid after the first successful apply; stays the same across undo and redo.
    EntityId entity() const noexcept { return id_; }
private:
    Scene& scene_;
    std::string name_;
    EntityId parent_, id_;
    EntityData snapshot_;
    std::optional<MeshRendererComponent> initial_mesh_;
    std::optional<RigidBodyComponent> initial_rigid_body_;
    std::optional<Transform> initial_transform_;
    bool created_{false};
};

// Adds, changes or removes (nullopt) the rigid body of an entity.
class SetRigidBodyCommand final : public EditCommand {
public:
    SetRigidBodyCommand(Scene& scene, EntityId entity, std::optional<RigidBodyComponent> value);
    const char* name() const noexcept override { return "Set Rigid Body"; }
    Result<void> apply() override;
    Result<void> undo() override;
private:
    Scene& scene_;
    EntityId entity_;
    std::optional<RigidBodyComponent> value_, previous_;
    bool captured_{false};
};

// Deletes one entity. Its children are promoted to roots (engine behaviour); undo re-attaches them
// in their original order. Use make_delete_subtree_command to delete a whole branch.
class DeleteEntityCommand final : public EditCommand {
public:
    DeleteEntityCommand(Scene& scene, EntityId entity);
    const char* name() const noexcept override { return "Delete Entity"; }
    Result<void> apply() override;
    Result<void> undo() override;
private:
    Scene& scene_;
    EntityId entity_;
    EntityData snapshot_;
    std::size_t parent_index_{Scene::append_index};
};

class ReparentEntityCommand final : public EditCommand {
public:
    ReparentEntityCommand(Scene& scene, EntityId child, EntityId new_parent,
                          std::size_t new_index = Scene::append_index);
    const char* name() const noexcept override { return "Reparent Entity"; }
    Result<void> apply() override;
    Result<void> undo() override;
private:
    Scene& scene_;
    EntityId child_, new_parent_, old_parent_;
    std::size_t new_index_, old_index_{Scene::append_index};
    bool captured_{false};
};

// Runs several commands as one user action. If one step fails, the steps already applied are
// undone and the failure is returned, so the scene is left as it was.
class CompoundCommand final : public EditCommand {
public:
    CompoundCommand(std::string name, std::vector<std::unique_ptr<EditCommand>> steps);
    const char* name() const noexcept override { return name_.c_str(); }
    Result<void> apply() override;
    Result<void> undo() override;
private:
    std::string name_;
    std::vector<std::unique_ptr<EditCommand>> steps_;
};

// Builds a single undoable action that deletes `root` and all of its descendants.
Result<std::unique_ptr<EditCommand>> make_delete_subtree_command(Scene& scene, EntityId root);

} // namespace a3d
