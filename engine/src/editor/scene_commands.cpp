#include "a3d/editor/scene_commands.hpp"

#include <algorithm>
#include <utility>

namespace a3d {
namespace {
constexpr std::size_t kMaximumNameBytes = 4096;  // Matches the scene file format limit.

Result<void> fail(ErrorCode code, const char* message) { return Result<void>::failure(code, message); }
Result<void> stale_handle() { return fail(ErrorCode::InvalidHandle, "Entity handle is stale or invalid"); }

bool valid_name(const std::string& name) {
    return !name.empty() && name.size() <= kMaximumNameBytes && name.find('\0') == std::string::npos;
}

std::size_t index_in_parent(const Scene& scene, const EntityData& data, EntityId id) {
    if (!data.parent.valid()) return Scene::append_index;
    const EntityData* parent = scene.find(data.parent);
    if (parent == nullptr) return Scene::append_index;
    const auto found = std::find(parent->children.begin(), parent->children.end(), id);
    return found == parent->children.end() ? Scene::append_index
                                           : static_cast<std::size_t>(found - parent->children.begin());
}
} // namespace

// ---- SetTransform ----------------------------------------------------------------------------
SetTransformCommand::SetTransformCommand(Scene& scene, EntityId entity, Transform value)
    : scene_(scene), entity_(entity), value_(value) {}

Result<void> SetTransformCommand::apply() {
    EntityData* data = scene_.find(entity_);
    if (data == nullptr) return stale_handle();
    if (!applied_valid_) {
        if (!value_.is_valid()) return fail(ErrorCode::InvalidArgument, "Transform contains non-finite values");
        const Transform before = data->transform;
        const auto result = scene_.set_local_transform(entity_, value_);
        if (!result) return result;
        previous_ = before;
        applied_ = scene_.find(entity_)->transform;  // Stored value (rotation normalized by the scene).
        applied_valid_ = true;
    } else {
        data->transform = applied_;  // Redo restores the exact stored bits.
    }
    return Result<void>::success();
}

Result<void> SetTransformCommand::undo() {
    if (!applied_valid_) return fail(ErrorCode::InvalidState, "Command was never applied");
    EntityData* data = scene_.find(entity_);
    if (data == nullptr) return stale_handle();
    data->transform = previous_;
    return Result<void>::success();
}

// ---- Rename ----------------------------------------------------------------------------------
RenameEntityCommand::RenameEntityCommand(Scene& scene, EntityId entity, std::string name)
    : scene_(scene), entity_(entity), name_(std::move(name)) {}

Result<void> RenameEntityCommand::apply() {
    EntityData* data = scene_.find(entity_);
    if (data == nullptr) return stale_handle();
    if (!valid_name(name_)) return fail(ErrorCode::InvalidArgument, "Entity name must be 1 to 4096 bytes without NUL");
    previous_ = data->name;
    data->name = name_;
    captured_ = true;
    return Result<void>::success();
}

Result<void> RenameEntityCommand::undo() {
    if (!captured_) return fail(ErrorCode::InvalidState, "Command was never applied");
    EntityData* data = scene_.find(entity_);
    if (data == nullptr) return stale_handle();
    data->name = previous_;
    return Result<void>::success();
}

// ---- Create ----------------------------------------------------------------------------------
CreateEntityCommand::CreateEntityCommand(Scene& scene, std::string name, EntityId parent)
    : scene_(scene), name_(std::move(name)), parent_(parent) {}

Result<void> CreateEntityCommand::apply() {
    if (!created_) {
        if (!valid_name(name_)) return fail(ErrorCode::InvalidArgument, "Entity name must be 1 to 4096 bytes without NUL");
        if (parent_.valid() && scene_.find(parent_) == nullptr) return stale_handle();
        const EntityId id = scene_.create_entity(name_);
        if (!id.valid()) return fail(ErrorCode::CapacityExceeded, "Could not allocate a scene entity");
        if (parent_.valid()) {
            const auto linked = scene_.set_parent(id, parent_);
            if (!linked) { (void)scene_.destroy_entity(id); return linked; }
        }
        if (initial_mesh_) {
            const auto configured = scene_.set_mesh_renderer(id, *initial_mesh_);
            if (!configured) { (void)scene_.destroy_entity(id); return configured; }
        }
        if (initial_rigid_body_) {
            const auto configured = scene_.set_rigid_body(id, initial_rigid_body_);
            if (!configured) { (void)scene_.destroy_entity(id); return configured; }
        }
        if (initial_transform_) {
            const auto placed = scene_.set_local_transform(id, *initial_transform_);
            if (!placed) { (void)scene_.destroy_entity(id); return placed; }
        }
        id_ = id;
        created_ = true;
        return Result<void>::success();
    }
    // Redo: bring the entity back under the same handle with the data it had when undone.
    const auto restored = scene_.restore_entity(id_, snapshot_);
    if (!restored) return restored;
    if (parent_.valid()) {
        const auto linked = scene_.set_parent(id_, parent_);
        if (!linked) { (void)scene_.destroy_entity(id_); return linked; }
    }
    return Result<void>::success();
}

Result<void> CreateEntityCommand::undo() {
    if (!created_) return fail(ErrorCode::InvalidState, "Command was never applied");
    const EntityData* data = scene_.find(id_);
    if (data == nullptr) return stale_handle();
    snapshot_ = *data;
    return scene_.destroy_entity(id_);
}

// ---- Rigid body ------------------------------------------------------------------------------
SetRigidBodyCommand::SetRigidBodyCommand(Scene& scene, EntityId entity, std::optional<RigidBodyComponent> value)
    : scene_(scene), entity_(entity), value_(value) {}

Result<void> SetRigidBodyCommand::apply() {
    const EntityData* data = scene_.find(entity_);
    if (data == nullptr) return stale_handle();
    const std::optional<RigidBodyComponent> before = data->rigid_body;
    const auto result = scene_.set_rigid_body(entity_, value_);
    if (!result) return result;
    previous_ = before;
    captured_ = true;
    return Result<void>::success();
}

Result<void> SetRigidBodyCommand::undo() {
    if (!captured_) return fail(ErrorCode::InvalidState, "Command was never applied");
    return scene_.set_rigid_body(entity_, previous_);
}

// ---- Delete ----------------------------------------------------------------------------------
DeleteEntityCommand::DeleteEntityCommand(Scene& scene, EntityId entity) : scene_(scene), entity_(entity) {}

Result<void> DeleteEntityCommand::apply() {
    const EntityData* data = scene_.find(entity_);
    if (data == nullptr) return stale_handle();
    const EntityData captured = *data;
    const std::size_t captured_index = index_in_parent(scene_, *data, entity_);
    const auto destroyed = scene_.destroy_entity(entity_);
    if (!destroyed) return destroyed;
    snapshot_ = captured;
    parent_index_ = captured_index;
    return Result<void>::success();
}

Result<void> DeleteEntityCommand::undo() {
    const auto restored = scene_.restore_entity(entity_, snapshot_);
    if (!restored) return restored;
    // On any failure below, destroying again returns the scene to its post-delete state.
    const auto rollback = [this](Result<void> error) { (void)scene_.destroy_entity(entity_); return error; };
    if (snapshot_.parent.valid()) {
        const auto linked = scene_.set_parent(entity_, snapshot_.parent, parent_index_);
        if (!linked) return rollback(linked);
    }
    for (std::size_t i = 0; i < snapshot_.children.size(); ++i) {
        const auto linked = scene_.set_parent(snapshot_.children[i], entity_, i);
        if (!linked) return rollback(linked);
    }
    return Result<void>::success();
}

// ---- Reparent --------------------------------------------------------------------------------
ReparentEntityCommand::ReparentEntityCommand(Scene& scene, EntityId child, EntityId new_parent, std::size_t new_index)
    : scene_(scene), child_(child), new_parent_(new_parent), new_index_(new_index) {}

Result<void> ReparentEntityCommand::apply() {
    const EntityData* data = scene_.find(child_);
    if (data == nullptr) return stale_handle();
    const EntityId before_parent = data->parent;
    const std::size_t before_index = index_in_parent(scene_, *data, child_);
    const auto moved = scene_.set_parent(child_, new_parent_, new_index_);
    if (!moved) return moved;
    old_parent_ = before_parent;
    old_index_ = before_index;
    captured_ = true;
    return Result<void>::success();
}

Result<void> ReparentEntityCommand::undo() {
    if (!captured_) return fail(ErrorCode::InvalidState, "Command was never applied");
    return scene_.set_parent(child_, old_parent_, old_index_);
}

// ---- Compound --------------------------------------------------------------------------------
CompoundCommand::CompoundCommand(std::string name, std::vector<std::unique_ptr<EditCommand>> steps)
    : name_(std::move(name)), steps_(std::move(steps)) {}

Result<void> CompoundCommand::apply() {
    if (steps_.empty()) return fail(ErrorCode::InvalidArgument, "Compound command has no steps");
    for (std::size_t i = 0; i < steps_.size(); ++i) {
        if (steps_[i] == nullptr) return fail(ErrorCode::InvalidArgument, "Compound command contains a null step");
        const auto applied = steps_[i]->apply();
        if (applied) continue;
        for (std::size_t back = i; back > 0; --back) {
            if (!steps_[back - 1]->undo())
                return fail(ErrorCode::InternalError, "Compound command failed and could not be rolled back");
        }
        return applied;
    }
    return Result<void>::success();
}

Result<void> CompoundCommand::undo() {
    for (std::size_t i = steps_.size(); i > 0; --i) {
        const auto reverted = steps_[i - 1]->undo();
        if (reverted) continue;
        for (std::size_t forward = i; forward < steps_.size(); ++forward) {
            if (!steps_[forward]->apply())
                return fail(ErrorCode::InternalError, "Compound undo failed and could not be rolled back");
        }
        return reverted;
    }
    return Result<void>::success();
}

Result<std::unique_ptr<EditCommand>> make_delete_subtree_command(Scene& scene, EntityId root) {
    using R = Result<std::unique_ptr<EditCommand>>;
    if (scene.find(root) == nullptr) return R::failure(ErrorCode::InvalidHandle, "Entity handle is stale or invalid");
    // Post-order walk: descendants are deleted before their parent so undo can rebuild top-down.
    struct Frame { EntityId id; std::size_t next; };
    std::vector<EntityId> order;
    std::vector<Frame> stack{{root, 0}};
    while (!stack.empty()) {
        const EntityData* data = scene.find(stack.back().id);
        if (data == nullptr || order.size() > scene.entity_count())
            return R::failure(ErrorCode::InternalError, "Scene hierarchy is inconsistent");
        if (stack.back().next < data->children.size()) {
            const EntityId child = data->children[stack.back().next++];
            stack.push_back({child, 0});
        } else {
            order.push_back(stack.back().id);
            stack.pop_back();
        }
    }
    if (order.size() == 1) return R::success(std::make_unique<DeleteEntityCommand>(scene, root));
    std::vector<std::unique_ptr<EditCommand>> steps;
    steps.reserve(order.size());
    for (const EntityId id : order) steps.push_back(std::make_unique<DeleteEntityCommand>(scene, id));
    return R::success(std::make_unique<CompoundCommand>("Delete Entity Subtree", std::move(steps)));
}

} // namespace a3d
