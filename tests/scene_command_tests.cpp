#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#include "a3d/editor/command_history.hpp"
#include "a3d/editor/scene_commands.hpp"
#include "a3d/serialization/scene_serializer.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}

using Bytes = std::vector<std::uint8_t>;
// The serialized scene captures names, transforms, hierarchy order and components.
Bytes state_of(const a3d::Scene& scene) {
    auto bytes = a3d::SceneSerializer::to_bytes(scene);
    return bytes ? bytes.value() : Bytes{};
}

a3d::Transform moved(float x) {
    a3d::Transform t;
    t.position = {x, 2.0F, -3.0F};
    t.rotation = a3d::Quaternion::from_euler_xyz({0.4F, 0.9F, -0.2F});
    t.scale = {1.0F, 2.0F, 1.5F};
    return t;
}

template <typename C, typename... Args>
a3d::Result<void> run(a3d::CommandHistory& history, Args&&... args) {
    return history.execute(std::make_unique<C>(std::forward<Args>(args)...));
}
} // namespace

int main() {
    {   // SetTransform
        a3d::Scene scene("S");
        const auto e = scene.create_entity("E");
        a3d::CommandHistory history;
        const Bytes before = state_of(scene);
        check(static_cast<bool>(run<a3d::SetTransformCommand>(history, scene, e, moved(5.0F))), "Execute SetTransform");
        const Bytes after = state_of(scene);
        check(after != before && scene.find(e)->transform.position.x == 5.0F, "Transform applied");
        check(static_cast<bool>(history.undo()) && state_of(scene) == before, "Undo restores exact state");
        check(static_cast<bool>(history.redo()) && state_of(scene) == after, "Redo restores exact state");
        a3d::Transform bad = moved(1.0F);
        bad.position.x = std::numeric_limits<float>::quiet_NaN();
        const std::size_t size_before = history.size();
        check(!run<a3d::SetTransformCommand>(history, scene, e, bad) && history.size() == size_before && state_of(scene) == after,
              "Non-finite transform is rejected and not recorded");
        check(!run<a3d::SetTransformCommand>(history, scene, a3d::EntityId{}, moved(1.0F)), "Invalid handle is rejected");
    }
    {   // Rename
        a3d::Scene scene("S");
        const auto e = scene.create_entity("Old");
        a3d::CommandHistory history;
        check(static_cast<bool>(run<a3d::RenameEntityCommand>(history, scene, e, "New")) && scene.find(e)->name == "New", "Rename applies");
        check(static_cast<bool>(history.undo()) && scene.find(e)->name == "Old", "Rename undo");
        check(static_cast<bool>(history.redo()) && scene.find(e)->name == "New", "Rename redo");
        check(!run<a3d::RenameEntityCommand>(history, scene, e, ""), "Empty name rejected");
        check(!run<a3d::RenameEntityCommand>(history, scene, e, std::string(5000, 'x')), "Oversized name rejected");
        check(!run<a3d::RenameEntityCommand>(history, scene, e, std::string("a\0b", 3)), "Name with NUL rejected");
        check(history.size() == 1, "Rejected renames are not in history");
    }
    {   // Create keeps its handle across undo/redo
        a3d::Scene scene("S");
        const auto parent = scene.create_entity("Parent");
        a3d::CommandHistory history;
        const Bytes before = state_of(scene);
        auto create = std::make_unique<a3d::CreateEntityCommand>(scene, "Child", parent);
        const a3d::CreateEntityCommand* observer = create.get();
        check(static_cast<bool>(history.execute(std::move(create))), "Execute Create");
        const a3d::EntityId made = observer->entity();
        const Bytes after = state_of(scene);
        check(scene.find(made) != nullptr && scene.find(made)->parent == parent, "Created entity is parented");
        check(static_cast<bool>(history.undo()) && scene.find(made) == nullptr && state_of(scene) == before, "Create undo removes entity");
        check(static_cast<bool>(history.redo()) && scene.find(made) != nullptr && state_of(scene) == after, "Create redo restores same handle");
        check(!run<a3d::CreateEntityCommand>(history, scene, "", parent), "Create with empty name rejected");
        check(!run<a3d::CreateEntityCommand>(history, scene, "X", a3d::EntityId{999, 1}), "Create under stale parent rejected");
    }
    {   // Delete: sibling position and children order are restored
        a3d::Scene scene("S");
        const auto root = scene.create_entity("Root");
        const auto a = scene.create_entity("A");
        const auto b = scene.create_entity("B");
        const auto c = scene.create_entity("C");
        const auto b1 = scene.create_entity("B1");
        const auto b2 = scene.create_entity("B2");
        for (auto id : {a, b, c}) (void)scene.set_parent(id, root);
        (void)scene.set_parent(b1, b);
        (void)scene.set_parent(b2, b);
        (void)scene.set_mesh_renderer(b, {9, 3, false});
        a3d::CommandHistory history;
        const Bytes before = state_of(scene);
        check(static_cast<bool>(run<a3d::DeleteEntityCommand>(history, scene, b)), "Execute Delete on middle child");
        check(scene.find(b) == nullptr && scene.find(b1)->parent == a3d::EntityId{}, "Delete promotes children to roots");
        check(static_cast<bool>(history.undo()), "Undo Delete");
        check(state_of(scene) == before, "Undo restores hierarchy, order and components");
        check(scene.find(b) != nullptr && scene.find(root)->children[1] == b && scene.find(b)->children[0] == b1 && scene.find(b)->children[1] == b2,
              "Original handles and positions are back");
        check(static_cast<bool>(history.redo()) && scene.find(b) == nullptr, "Redo Delete");
    }
    {   // Delete subtree as one action
        a3d::Scene scene("S");
        const auto root = scene.create_entity("Root");
        const auto kid = scene.create_entity("Kid");
        const auto grandkid = scene.create_entity("Grandkid");
        const auto other = scene.create_entity("Other");
        (void)scene.set_parent(kid, root);
        (void)scene.set_parent(grandkid, kid);
        a3d::CommandHistory history;
        const Bytes before = state_of(scene);
        auto command = a3d::make_delete_subtree_command(scene, root);
        check(static_cast<bool>(command), "Build delete-subtree command");
        check(static_cast<bool>(history.execute(command.take_value())), "Execute delete-subtree");
        check(scene.entity_count() == 1 && scene.find(other) != nullptr, "Whole branch deleted, unrelated entity kept");
        check(history.size() == 1, "Subtree delete is a single history entry");
        check(static_cast<bool>(history.undo()) && state_of(scene) == before, "One undo restores the whole branch");
        check(scene.find(grandkid)->parent == kid && scene.find(kid)->parent == root, "Branch links restored under original handles");
        check(!a3d::make_delete_subtree_command(scene, a3d::EntityId{77, 1}), "Delete-subtree on stale handle fails");
    }
    {   // Reparent
        a3d::Scene scene("S");
        const auto p = scene.create_entity("P");
        const auto q = scene.create_entity("Q");
        const auto x = scene.create_entity("X");
        const auto y = scene.create_entity("Y");
        (void)scene.set_parent(x, p);
        (void)scene.set_parent(y, p);
        a3d::CommandHistory history;
        const Bytes before = state_of(scene);
        check(static_cast<bool>(run<a3d::ReparentEntityCommand>(history, scene, x, q)), "Reparent to another parent");
        check(scene.find(x)->parent == q && scene.find(p)->children.size() == 1, "Reparent applied");
        check(static_cast<bool>(history.undo()) && state_of(scene) == before, "Reparent undo restores position among siblings");
        check(static_cast<bool>(run<a3d::ReparentEntityCommand>(history, scene, x, p, 1)), "Reorder within the same parent");
        check(scene.find(p)->children[0] == y && scene.find(p)->children[1] == x, "Child moved to requested index");
        check(static_cast<bool>(history.undo()) && state_of(scene) == before, "Reorder undo");
        const std::size_t size_before = history.size();
        check(!run<a3d::ReparentEntityCommand>(history, scene, p, x), "Reparenting under a descendant (cycle) is rejected");
        check(history.size() == size_before && state_of(scene) == before, "Failed reparent leaves scene and history untouched");
    }
    {   // Compound rollback
        a3d::Scene scene("S");
        const auto p = scene.create_entity("P");
        const auto c = scene.create_entity("C");
        (void)scene.set_parent(c, p);
        a3d::CommandHistory history;
        const Bytes before = state_of(scene);
        std::vector<std::unique_ptr<a3d::EditCommand>> steps;
        steps.push_back(std::make_unique<a3d::SetTransformCommand>(scene, p, moved(8.0F)));
        steps.push_back(std::make_unique<a3d::RenameEntityCommand>(scene, c, "Renamed"));
        steps.push_back(std::make_unique<a3d::ReparentEntityCommand>(scene, p, c));  // cycle: must fail
        const auto result = history.execute(std::make_unique<a3d::CompoundCommand>("Bad group", std::move(steps)));
        check(!result, "Compound with a failing step fails");
        check(state_of(scene) == before && history.size() == 0, "Failed compound rolls back every step and is not recorded");

        std::vector<std::unique_ptr<a3d::EditCommand>> good;
        good.push_back(std::make_unique<a3d::SetTransformCommand>(scene, p, moved(8.0F)));
        good.push_back(std::make_unique<a3d::RenameEntityCommand>(scene, c, "Renamed"));
        check(static_cast<bool>(history.execute(std::make_unique<a3d::CompoundCommand>("Group", std::move(good)))), "Valid compound executes");
        check(history.size() == 1 && scene.find(c)->name == "Renamed", "Compound is one history entry");
        check(static_cast<bool>(history.undo()) && state_of(scene) == before, "One undo reverts the whole group");
        check(!history.execute(std::make_unique<a3d::CompoundCommand>("Empty", std::vector<std::unique_ptr<a3d::EditCommand>>{})),
              "Empty compound is rejected");
    }
    {   // Long mixed session: undo all, redo all, compare against recorded states.
        a3d::Scene scene("Session");
        a3d::CommandHistory history;
        std::vector<Bytes> states{state_of(scene)};
        auto record = [&](a3d::Result<void> r) { if (r) states.push_back(state_of(scene)); return static_cast<bool>(r); };

        auto make_a = std::make_unique<a3d::CreateEntityCommand>(scene, "A");
        const a3d::CreateEntityCommand* a_ptr = make_a.get();
        bool ok = record(history.execute(std::move(make_a)));
        const a3d::EntityId a = a_ptr->entity();
        auto make_b = std::make_unique<a3d::CreateEntityCommand>(scene, "B", a);
        const a3d::CreateEntityCommand* b_ptr = make_b.get();
        ok = record(history.execute(std::move(make_b))) && ok;
        const a3d::EntityId b = b_ptr->entity();
        ok = record(run<a3d::SetTransformCommand>(history, scene, b, moved(3.0F))) && ok;
        ok = record(run<a3d::RenameEntityCommand>(history, scene, a, "Alpha")) && ok;
        auto make_c = std::make_unique<a3d::CreateEntityCommand>(scene, "C");
        const a3d::CreateEntityCommand* c_ptr = make_c.get();
        ok = record(history.execute(std::move(make_c))) && ok;
        const a3d::EntityId c = c_ptr->entity();
        ok = record(run<a3d::ReparentEntityCommand>(history, scene, c, a, 0)) && ok;
        auto subtree = a3d::make_delete_subtree_command(scene, a);
        ok = ok && subtree && record(history.execute(subtree.take_value()));
        check(ok && history.size() == 7, "Mixed session executes");

        bool undo_ok = true;
        for (std::size_t i = states.size() - 1; i > 0; --i) {
            undo_ok = undo_ok && history.undo() && state_of(scene) == states[i - 1];
        }
        check(undo_ok && scene.entity_count() == 0, "Undoing the whole session matches every recorded state");
        bool redo_ok = true;
        for (std::size_t i = 1; i < states.size(); ++i) {
            redo_ok = redo_ok && history.redo() && state_of(scene) == states[i];
        }
        check(redo_ok, "Redoing the whole session matches every recorded state");
        check(static_cast<bool>(history.undo()) && static_cast<bool>(history.undo()) && static_cast<bool>(history.undo()), "Partial undo");
        check(static_cast<bool>(run<a3d::RenameEntityCommand>(history, scene, a, "Branch")) && !history.can_redo(),
              "New command discards the redo tail");
        (void)b;
    }
    {   // Scene::restore_entity contract
        a3d::Scene scene("S");
        const auto e = scene.create_entity("E");
        check(!scene.restore_entity(e, a3d::EntityData{}), "Restoring a live entity fails");
        check(!scene.restore_entity(a3d::EntityId{50, 1}, a3d::EntityData{}), "Restoring a nonexistent slot fails");
        (void)scene.destroy_entity(e);
        check(!scene.restore_entity(a3d::EntityId{e.index, e.generation + 5}, a3d::EntityData{}), "Restoring with the wrong generation fails");
        check(static_cast<bool>(scene.restore_entity(e, a3d::EntityData{})) && scene.find(e) != nullptr, "Restoring with the right handle succeeds");
        check(scene.entity_count() == 1, "Entity count is correct after restore");
        const auto fresh = scene.create_entity("Fresh");
        check(fresh.index != e.index, "Restored slot is no longer handed out as free");
    }
    return failures == 0 ? 0 : 1;
}
