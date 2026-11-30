#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include "a3d/core/resource_pool.hpp"
#include "a3d/editor/command_history.hpp"
#include "a3d/geometry/mesh.hpp"
#include "a3d/math/matrix4.hpp"
#include "a3d/render/render_device.hpp"
#include "a3d/runtime/engine.hpp"
#include "a3d/scene/scene.hpp"
namespace {
int failures=0;
void check(bool ok,const std::string& text) {
    if(!ok) { ++failures; std::cerr<<"[FAIL] "<<text<<'\n'; }
    else std::cout<<"[PASS] "<<text<<'\n';
}
bool near(float a,float b,float e=1.0e-4F) { return std::fabs(a-b)<=e; }
struct TestResourceTag {};
class TestRenderDevice final:public a3d::RenderDevice {
public:
    a3d::Result<a3d::RenderDeviceInfo> initialize(const a3d::RenderDeviceConfig&) override {
        initialized=true;
        return a3d::Result<a3d::RenderDeviceInfo>::success({"Test backend",4096,false,false});
    }
    void shutdown() noexcept override { initialized=false; }
    a3d::Result<a3d::GpuMeshHandle> upload_mesh(const a3d::MeshData& mesh) override {
        const auto status=mesh.validate();
        if(!status) return a3d::Result<a3d::GpuMeshHandle>::failure(status.error().code,status.error().message);
        return meshes.insert(mesh);
    }
    a3d::Result<void> release_mesh(a3d::GpuMeshHandle h) override { return meshes.erase(h); }
    a3d::Result<void> render(const a3d::RenderFramePacket& frame) override {
        if(!initialized||frame.width==0||frame.height==0)
            return a3d::Result<void>::failure(a3d::ErrorCode::InvalidState,"Test backend is not ready");
        for(const auto& draw:frame.draws) if(!meshes.get(draw.mesh))
            return a3d::Result<void>::failure(a3d::ErrorCode::InvalidHandle,"Draw references an invalid mesh");
        return a3d::Result<void>::success();
    }
private:
    bool initialized{false};
    a3d::ResourcePool<a3d::MeshData,a3d::GpuMeshTag> meshes;
};
struct CounterCommand final:a3d::EditCommand {
    CounterCommand(int& v,int d):value(v),delta(d){}
    const char* name() const noexcept override { return "Counter"; }
    a3d::Result<void> apply() override { value+=delta; return a3d::Result<void>::success(); }
    a3d::Result<void> undo() override { value-=delta; return a3d::Result<void>::success(); }
    int& value; int delta;
};
void test_math() {
    const a3d::Vec3 x{1,0,0},y{0,1,0};
    check(x.cross(y).nearly_equal({0,0,1}),"Vector cross product uses a right-handed coordinate system");
    const auto q=a3d::Quaternion::from_axis_angle({0,0,1},1.57079632679F);
    const auto rotated=q.rotate(x);
    check(near(rotated.x,0)&&near(rotated.y,1),"Quaternion rotates a vector around an axis");
    const auto matrix=a3d::Mat4::translation({4,2,-1})*a3d::Mat4::scale({2,2,2});
    check(matrix.transform_point({1,1,1}).nearly_equal({6,4,1}),"Matrix composes translation and scale");
}
void test_scene() {
    a3d::Scene scene("Test Scene");
    const auto parent=scene.create_entity("Root"),child=scene.create_entity("Camera");
    a3d::Transform pt; pt.position={3,0,0}; a3d::Transform ct; ct.position={0,2,0};
    check(static_cast<bool>(scene.set_local_transform(parent,pt)),"Scene accepts finite local transforms");
    check(static_cast<bool>(scene.set_local_transform(child,ct)),"Child accepts a local transform");
    check(static_cast<bool>(scene.set_parent(child,parent)),"Scene attaches a child to a parent");
    const auto world=scene.world_matrix(child);
    check(static_cast<bool>(world)&&world.value().transform_point({0,0,0}).nearly_equal({3,2,0}),
          "World transform includes the complete parent chain");
    const auto cycle=scene.set_parent(parent,child);
    check(!cycle&&cycle.error().code==a3d::ErrorCode::HierarchyCycle,"Scene rejects hierarchy cycles");
    check(static_cast<bool>(scene.set_camera(child,a3d::CameraComponent{})),"Camera component attaches to an entity");
    a3d::CameraComponent bad; bad.near_clip=500; bad.far_clip=10;
    check(!scene.set_camera(child,bad),"Camera rejects invalid clipping ranges");
    check(static_cast<bool>(scene.destroy_entity(parent)),"Scene destroys a valid entity");
    const auto* child_data=scene.find(child);
    check(child_data&&!child_data->parent.valid(),"Destroying a parent safely detaches its children");
    check(scene.find(parent)==nullptr,"Destroyed entity handles become invalid");
    const auto replacement=scene.create_entity("Replacement");
    check(replacement.index==parent.index&&replacement.generation!=parent.generation,"Reused slots receive a new generation");
    check(!scene.destroy_entity(parent),"Stale handles cannot destroy a replacement entity");
}
void test_geometry() {
    const auto cube=a3d::make_primitive(a3d::PrimitiveType::Cube);
    check(static_cast<bool>(cube),"Primitive factory creates a cube mesh");
    if(cube) {
        check(cube.value().vertices.size()==24&&cube.value().indices.size()==36,"Cube keeps independent vertices for six face normals");
        const auto bounds=cube.value().bounds();
        check(bounds.valid&&bounds.minimum.nearly_equal({-0.5F,-0.5F,-0.5F})&&
              bounds.maximum.nearly_equal({0.5F,0.5F,0.5F}),"Cube calculates an axis-aligned bound");
        a3d::MeshData damaged=cube.value(); damaged.indices[0]=999999;
        check(!damaged.validate(),"Mesh validation rejects out-of-range indices");
    }
    for(const auto type:{a3d::PrimitiveType::Plane,a3d::PrimitiveType::UvSphere,a3d::PrimitiveType::Cylinder,a3d::PrimitiveType::Cone}) {
        const auto mesh=a3d::make_primitive(type);
        check(static_cast<bool>(mesh)&&static_cast<bool>(mesh.value().validate()),"Primitive factory generates valid indexed geometry");
    }
    a3d::PrimitiveOptions invalid; invalid.size=0;
    check(!a3d::make_primitive(a3d::PrimitiveType::Cube,invalid),"Primitive factory rejects invalid dimensions");
}
void test_resources_and_history() {
    a3d::ResourcePool<std::string,TestResourceTag> pool;
    const auto first=pool.insert(std::string("mesh-data"));
    check(static_cast<bool>(first),"Resource pool inserts an asset");
    if(first) {
        const auto handle=first.value();
        check(pool.get(handle)&&*pool.get(handle)=="mesh-data","Typed handle resolves its asset");
        check(static_cast<bool>(pool.erase(handle)),"Resource pool releases an asset");
        const auto second=pool.insert(std::string("material-data"));
        check(static_cast<bool>(second)&&second.value().index==handle.index&&second.value().generation!=handle.generation,
              "Resource slot reuse changes its generation");
        check(pool.get(handle)==nullptr,"Stale resource handles cannot access replacement assets");
    }
    int value=0; a3d::CommandHistory history(2);
    check(static_cast<bool>(history.execute(std::make_unique<CounterCommand>(value,3)))&&value==3,"History applies an edit command");
    check(static_cast<bool>(history.execute(std::make_unique<CounterCommand>(value,4)))&&value==7,"History applies a second edit");
    check(static_cast<bool>(history.undo())&&value==3,"History undoes the most recent command");
    check(static_cast<bool>(history.redo())&&value==7,"History redoes a command");
    check(static_cast<bool>(history.undo())&&static_cast<bool>(history.undo())&&value==0,"History rewinds the applied sequence");
    check(static_cast<bool>(history.execute(std::make_unique<CounterCommand>(value,5)))&&value==5&&!history.can_redo(),
          "A new edit discards the previous redo branch");
}
void test_renderer_contract() {
    TestRenderDevice device;
    check(static_cast<bool>(device.initialize({})),"Renderer backend initializes through its interface");
    const auto mesh=a3d::make_primitive(a3d::PrimitiveType::Cube);
    if(mesh) {
        const auto gpu=device.upload_mesh(mesh.value());
        check(static_cast<bool>(gpu),"Renderer backend uploads validated mesh data");
        if(gpu) {
            a3d::RenderFramePacket frame; frame.width=1280; frame.height=720;
            frame.draws.push_back({gpu.value(),a3d::Mat4::identity()});
            check(static_cast<bool>(device.render(frame)),"Renderer backend accepts a valid frame packet");
            check(static_cast<bool>(device.release_mesh(gpu.value())),"Renderer backend releases a GPU mesh handle");
            check(!device.render(frame),"Renderer backend rejects stale GPU resource handles");
        }
    }
    device.shutdown();
}
void test_engine_lifecycle() {
    a3d::EngineConfig config; config.maximum_fixed_steps_per_frame=4; a3d::Engine engine(config);
    check(!engine.tick(0.016),"Engine rejects updates before initialization");
    check(static_cast<bool>(engine.initialize()),"Engine initializes its default scene");
    check(engine.active_scene()!=nullptr,"Initialized engine exposes an active scene");
    check(static_cast<bool>(engine.start()),"Engine starts from initialized state");
    check(!engine.start(),"Engine rejects a duplicate start");
    check(static_cast<bool>(engine.tick(1.0)),"Engine clamps an unusually large frame delta");
    check(engine.frame_stats().fixed_steps==4,"Fixed-step loop respects its per-frame work budget");
    check(engine.frame_stats().discarded_time_seconds>0,"Engine reports discarded frame time");
    check(static_cast<bool>(engine.stop()),"Engine stops from running state");
    check(static_cast<bool>(engine.start()),"Stopped engine can restart");
    check(static_cast<bool>(engine.stop()),"Restarted engine stops cleanly");
    check(static_cast<bool>(engine.shutdown()),"Stopped engine releases its scene");
    check(engine.active_scene()==nullptr,"Shutdown releases the active scene");
}
}
int main() {
    test_math(); test_scene(); test_geometry(); test_resources_and_history();
    test_renderer_contract(); test_engine_lifecycle();
    if(failures) { std::cerr<<failures<<" test(s) failed\n"; return EXIT_FAILURE; }
    std::cout<<"All core tests passed.\n"; return EXIT_SUCCESS;
}
