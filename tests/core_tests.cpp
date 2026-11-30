#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include "a3d/geometry/mesh.hpp"
#include "a3d/math/matrix4.hpp"
#include "a3d/runtime/engine.hpp"
#include "a3d/scene/scene.hpp"
namespace {
int failures=0;
void check(bool ok,const std::string& text) {
    if(!ok) { ++failures; std::cerr<<"[FAIL] "<<text<<'\n'; }
    else std::cout<<"[PASS] "<<text<<'\n';
}
bool near(float a,float b,float e=1.0e-4F) { return std::fabs(a-b)<=e; }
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
    a3d::Transform pt; pt.position={3,0,0};
    a3d::Transform ct; ct.position={0,2,0};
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
    check(child_data!=nullptr&&!child_data->parent.valid(),"Destroying a parent safely detaches its children");
    check(scene.find(parent)==nullptr,"Destroyed entity handles become invalid");
    const auto replacement=scene.create_entity("Replacement");
    check(replacement.index==parent.index&&replacement.generation!=parent.generation,"Reused slots receive a new generation");
    check(!scene.destroy_entity(parent),"Stale handles cannot destroy a replacement entity");
}
void test_geometry() {
    const auto cube=a3d::make_primitive(a3d::PrimitiveType::Cube);
    check(static_cast<bool>(cube),"Primitive factory creates a cube mesh");
    if(cube) {
        check(cube.value().vertices.size()==24&&cube.value().indices.size()==36,
              "Cube keeps independent vertices for six face normals");
        const auto bounds=cube.value().bounds();
        check(bounds.valid&&bounds.minimum.nearly_equal({-0.5F,-0.5F,-0.5F})&&
              bounds.maximum.nearly_equal({0.5F,0.5F,0.5F}),"Cube calculates an axis-aligned bound");
        a3d::MeshData damaged=cube.value(); damaged.indices[0]=999999;
        check(!damaged.validate(),"Mesh validation rejects out-of-range indices");
    }
    for(const auto type:{a3d::PrimitiveType::Plane,a3d::PrimitiveType::UvSphere,
                         a3d::PrimitiveType::Cylinder,a3d::PrimitiveType::Cone}) {
        const auto mesh=a3d::make_primitive(type);
        check(static_cast<bool>(mesh)&&static_cast<bool>(mesh.value().validate()),
              "Primitive factory generates valid indexed geometry");
    }
    a3d::PrimitiveOptions invalid; invalid.size=0;
    check(!a3d::make_primitive(a3d::PrimitiveType::Cube,invalid),"Primitive factory rejects invalid dimensions");
}
void test_engine_lifecycle() {
    a3d::EngineConfig config; config.maximum_fixed_steps_per_frame=4;
    a3d::Engine engine(config);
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
    test_math(); test_scene(); test_geometry(); test_engine_lifecycle();
    if(failures) { std::cerr<<failures<<" test(s) failed\n"; return EXIT_FAILURE; }
    std::cout<<"All core tests passed.\n"; return EXIT_SUCCESS;
}
