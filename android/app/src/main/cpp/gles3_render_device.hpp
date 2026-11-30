#pragma once

#include <cstdint>
#include <vector>
#include "a3d/render/render_device.hpp"

namespace a3d::android {

class Gles3RenderDevice final : public RenderDevice {
public:
    Gles3RenderDevice() = default;
    ~Gles3RenderDevice() override = default;

    Result<RenderDeviceInfo> initialize(const RenderDeviceConfig& config) override;
    void shutdown() noexcept override;
    Result<GpuMeshHandle> upload_mesh(const MeshData& mesh) override;
    Result<void> release_mesh(GpuMeshHandle mesh) override;
    Result<void> render(const RenderFramePacket& frame) override;

private:
    struct GpuMesh {
        std::uint32_t vertex_array{0};
        std::uint32_t vertex_buffer{0};
        std::uint32_t index_buffer{0};
        std::uint32_t index_count{0};
    };
    using MeshPool = ResourcePool<GpuMesh, GpuMeshTag>;

    Result<std::uint32_t> create_program();
    void destroy_mesh(GpuMesh& mesh) noexcept;

    MeshPool meshes_;
    std::vector<GpuMeshHandle> live_handles_;
    std::uint32_t program_{0};
    int view_location_{-1};
    int projection_location_{-1};
    int model_location_{-1};
    int color_location_{-1};
    bool initialized_{false};
};

} // namespace a3d::android
