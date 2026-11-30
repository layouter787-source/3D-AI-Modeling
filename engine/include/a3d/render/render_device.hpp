#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "a3d/core/resource_pool.hpp"
#include "a3d/core/result.hpp"
#include "a3d/geometry/mesh.hpp"
#include "a3d/math/matrix4.hpp"
namespace a3d {
struct GpuMeshTag;
using GpuMeshHandle=ResourceHandle<GpuMeshTag>;
struct RenderDeviceConfig { bool enable_validation{false}; std::uint32_t frames_in_flight{2}; };
struct RenderDeviceInfo {
    std::string backend_name;
    std::uint32_t maximum_texture_dimension{0};
    bool supports_compute{false},supports_hdr{false};
};
struct RenderCameraPacket { Mat4 view{Mat4::identity()}; Mat4 projection{Mat4::identity()}; };
struct RenderDrawPacket { GpuMeshHandle mesh; Mat4 world{Mat4::identity()}; };
struct RenderFramePacket {
    std::uint32_t width{0},height{0};
    Vec3 clear_color{0.08F,0.08F,0.08F};
    RenderCameraPacket camera;
    std::vector<RenderDrawPacket> draws;
};
// Backend boundary: scene, geometry and editor code must not call Vulkan/GLES directly.
// Concrete Android Vulkan and OpenGL ES implementations belong in separate driver modules.
class RenderDevice {
public:
    virtual ~RenderDevice()=default;
    virtual Result<RenderDeviceInfo> initialize(const RenderDeviceConfig& config)=0;
    virtual void shutdown() noexcept=0;
    virtual Result<GpuMeshHandle> upload_mesh(const MeshData& mesh)=0;
    virtual Result<void> release_mesh(GpuMeshHandle mesh)=0;
    virtual Result<void> render(const RenderFramePacket& frame)=0;
};
} // namespace a3d
