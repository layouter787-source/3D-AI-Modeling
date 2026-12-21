#include "a3d/scene/scene.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace a3d {
Scene::Scene(std::string name) : name_(std::move(name)) {}
void Scene::set_name(std::string name) { name_=std::move(name); }

EntityId Scene::create_entity(std::string name) {
    std::uint32_t index=0;
    if(!free_indices_.empty()) { index=free_indices_.back(); free_indices_.pop_back(); }
    else {
        if(slots_.size()>=static_cast<std::size_t>(EntityId::invalid_index)) return {};
        index=static_cast<std::uint32_t>(slots_.size());
        slots_.emplace_back();
    }
    Slot& slot=slots_[index];
    slot.alive=true; slot.data=EntityData{}; slot.data.name=std::move(name);
    ++alive_count_;
    return {index,slot.generation};
}

Result<void> Scene::destroy_entity(EntityId entity) {
    EntityData* data=find(entity);
    if(data==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    detach_from_parent(entity,*data);
    for(const EntityId child_id:data->children) if(EntityData* child=find(child_id)) child->parent={};
    Slot& slot=slots_[entity.index];
    slot.data=EntityData{}; slot.alive=false; ++slot.generation;
    if(slot.generation==0) slot.generation=1;
    free_indices_.push_back(entity.index); --alive_count_;
    return Result<void>::success();
}

Result<void> Scene::set_parent(EntityId child_id,EntityId parent_id) {
    return set_parent(child_id,parent_id,append_index);
}

Result<void> Scene::restore_entity(EntityId entity,EntityData data) {
    if(!entity.valid()||entity.index>=slots_.size())
        return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle does not refer to an existing slot");
    Slot& slot=slots_[entity.index];
    std::uint32_t expected=entity.generation+1;
    if(expected==0) expected=1;
    if(slot.alive||slot.generation!=expected)
        return Result<void>::failure(ErrorCode::InvalidState,"Entity slot is not in the state required to restore this handle");
    data.parent={}; data.children.clear();
    slot.data=std::move(data); slot.alive=true; slot.generation=entity.generation;
    free_indices_.erase(std::remove(free_indices_.begin(),free_indices_.end(),entity.index),free_indices_.end());
    ++alive_count_;
    return Result<void>::success();
}

Result<void> Scene::set_parent(EntityId child_id,EntityId parent_id,std::size_t child_index) {
    EntityData* child=find(child_id);
    if(child==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Child entity handle is stale or invalid");
    if(parent_id.valid()&&find(parent_id)==nullptr)
        return Result<void>::failure(ErrorCode::InvalidHandle,"Parent entity handle is stale or invalid");
    if(child_id==parent_id) return Result<void>::failure(ErrorCode::HierarchyCycle,"An entity cannot be its own parent");
    if(parent_id.valid()&&is_ancestor(child_id,parent_id))
        return Result<void>::failure(ErrorCode::HierarchyCycle,"Parent assignment would create a hierarchy cycle");
    if(child->parent==parent_id&&child_index==append_index) return Result<void>::success();
    detach_from_parent(child_id,*child); child->parent=parent_id;
    if(parent_id.valid()) {
        auto& siblings=find(parent_id)->children;
        const std::size_t position=std::min(child_index,siblings.size());
        siblings.insert(siblings.begin()+static_cast<std::ptrdiff_t>(position),child_id);
    }
    return Result<void>::success();
}

Result<void> Scene::set_local_transform(EntityId entity,const Transform& transform) {
    EntityData* data=find(entity);
    if(data==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    if(!transform.is_valid()) return Result<void>::failure(ErrorCode::InvalidArgument,"Transform contains a non-finite value");
    data->transform=transform; data->transform.rotation=data->transform.rotation.normalized();
    return Result<void>::success();
}

Result<Mat4> Scene::world_matrix(EntityId entity) const {
    if(find(entity)==nullptr) return Result<Mat4>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    std::vector<const EntityData*> chain;
    EntityId cursor=entity;
    std::size_t guard=0;
    while(cursor.valid()) {
        const EntityData* data=find(cursor);
        if(data==nullptr) return Result<Mat4>::failure(ErrorCode::InvalidHandle,"Scene hierarchy contains a stale parent handle");
        chain.push_back(data); cursor=data->parent;
        if(++guard>slots_.size()) return Result<Mat4>::failure(ErrorCode::HierarchyCycle,"Scene hierarchy contains a cycle");
    }
    Mat4 result=Mat4::identity();
    for(auto it=chain.rbegin();it!=chain.rend();++it) result=result*(*it)->transform.local_matrix();
    return Result<Mat4>::success(result);
}

Result<void> Scene::set_mesh_renderer(EntityId entity,MeshRendererComponent component) {
    EntityData* data=find(entity);
    if(data==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    data->mesh_renderer=component; return Result<void>::success();
}
Result<void> Scene::set_camera(EntityId entity,CameraComponent component) {
    EntityData* data=find(entity);
    if(data==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    if(component.vertical_fov_degrees<=1.0F||component.vertical_fov_degrees>=179.0F||
       component.near_clip<=0.0F||component.far_clip<=component.near_clip)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Camera projection parameters are invalid");
    data->camera=component; return Result<void>::success();
}
Result<void> Scene::set_light(EntityId entity,LightComponent component) {
    EntityData* data=find(entity);
    if(data==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    if(!component.color.is_finite()||component.intensity<0.0F||component.range<=0.0F)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Light parameters are invalid");
    data->light=component; return Result<void>::success();
}

Result<void> Scene::set_rigid_body(EntityId entity,std::optional<RigidBodyComponent> component) {
    EntityData* data=find(entity);
    if(data==nullptr) return Result<void>::failure(ErrorCode::InvalidHandle,"Entity handle is stale or invalid");
    if(component) {
        const RigidBodyComponent& c=*component;
        if(!std::isfinite(c.mass)||!std::isfinite(c.restitution)||!std::isfinite(c.friction)||
           (!c.is_static&&c.mass<=0.0F)||c.restitution<0.0F||c.restitution>1.0F||c.friction<0.0F)
            return Result<void>::failure(ErrorCode::InvalidArgument,"Rigid body parameters are invalid");
    }
    data->rigid_body=component; return Result<void>::success();
}

EntityData* Scene::find(EntityId entity) noexcept {
    if(!entity.valid()||entity.index>=slots_.size()) return nullptr;
    Slot& slot=slots_[entity.index];
    return slot.alive&&slot.generation==entity.generation ? &slot.data : nullptr;
}
const EntityData* Scene::find(EntityId entity) const noexcept {
    if(!entity.valid()||entity.index>=slots_.size()) return nullptr;
    const Slot& slot=slots_[entity.index];
    return slot.alive&&slot.generation==entity.generation ? &slot.data : nullptr;
}
std::vector<EntityId> Scene::entities() const {
    std::vector<EntityId> result; result.reserve(alive_count_);
    for(std::size_t i=0;i<slots_.size();++i) if(slots_[i].alive)
        result.push_back({static_cast<std::uint32_t>(i),slots_[i].generation});
    return result;
}
bool Scene::is_ancestor(EntityId ancestor,EntityId entity) const noexcept {
    EntityId cursor=entity; std::size_t guard=0;
    while(cursor.valid()) {
        if(cursor==ancestor) return true;
        const EntityData* data=find(cursor);
        if(data==nullptr) return false;
        cursor=data->parent;
        if(++guard>slots_.size()) return true;
    }
    return false;
}
void Scene::detach_from_parent(EntityId entity,EntityData& data) noexcept {
    if(!data.parent.valid()) return;
    if(EntityData* parent=find(data.parent)) {
        auto& children=parent->children;
        children.erase(std::remove(children.begin(),children.end(),entity),children.end());
    }
    data.parent={};
}
} // namespace a3d
