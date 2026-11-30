#pragma once
#include <cstdint>
#include <memory>
#include "a3d/core/result.hpp"
#include "a3d/scene/scene.hpp"

namespace a3d {
enum class EngineState { Created, Initialized, Running, Stopped, Shutdown };
struct EngineConfig {
    double fixed_step_seconds{1.0/60.0};
    double maximum_frame_seconds{0.25};
    std::uint32_t maximum_fixed_steps_per_frame{8};
};
struct FrameStats {
    std::uint64_t frame_index{0};
    std::uint32_t fixed_steps{0};
    double accepted_delta_seconds{0.0};
    double discarded_time_seconds{0.0};
};
class Engine {
public:
    explicit Engine(EngineConfig config={});
    Result<void> initialize();
    Result<void> start();
    Result<void> stop();
    Result<void> shutdown();
    Result<void> tick(double frame_delta_seconds);
    EngineState state() const noexcept { return state_; }
    Scene* active_scene() noexcept { return active_scene_.get(); }
    const Scene* active_scene() const noexcept { return active_scene_.get(); }
    const FrameStats& frame_stats() const noexcept { return frame_stats_; }
private:
    EngineConfig config_;
    EngineState state_{EngineState::Created};
    std::unique_ptr<Scene> active_scene_;
    double fixed_accumulator_{0.0};
    FrameStats frame_stats_;
};
} // namespace a3d
