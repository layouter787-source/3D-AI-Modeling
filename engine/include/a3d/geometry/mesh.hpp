#pragma once
#include <cstdint>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/math/vector2.hpp"
#include "a3d/math/vector3.hpp"
namespace a3d {
struct MeshVertex { Vec3 position; Vec3 normal; Vec2 uv; };
struct Aabb { Vec3 minimum; Vec3 maximum; bool valid{false}; };
struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> indices;
    bool empty() const noexcept { return vertices.empty()||indices.empty(); }
    Result<void> validate() const;
    void recalculate_normals();
    Aabb bounds() const;
};
enum class PrimitiveType { Cube, Plane, UvSphere, Cylinder, Cone };
struct PrimitiveOptions {
    float size{1.0F};
    std::uint32_t radial_segments{24};
    std::uint32_t height_segments{1};
    std::uint32_t ring_segments{12};
};
Result<MeshData> make_primitive(PrimitiveType type,const PrimitiveOptions& options={});
} // namespace a3d
