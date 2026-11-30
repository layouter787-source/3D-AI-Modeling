#include "a3d/runtime/engine.hpp"
#include <cmath>

namespace a3d {
Engine::Engine(EngineConfig config) : config_(config) {
    if(!std::isfinite(config_.fixed_step_seconds)||config_.fixed_step_seconds<=0.0)
        config_.fixed_step_seconds=1.0/60.0;
    if(!std::isfinite(config_.maximum_frame_seconds)||config_.maximum_frame_seconds<=0.0)
        config_.maximum_frame_seconds=0.25;
    if(config_.maximum_fixed_steps_per_frame==0) config_.maximum_fixed_steps_per_frame=1;
}
Result<void> Engine::initialize() {
    if(state_!=EngineState::Created)
        return Result<void>::failure(ErrorCode::InvalidState,"Engine can only be initialized once");
    active_scene_=std::make_unique<Scene>("Main Scene");
    fixed_accumulator_=0.0; frame_stats_=FrameStats{}; state_=EngineState::Initialized;
    return Result<void>::success();
}
Result<void> Engine::start() {
    if(state_!=EngineState::Initialized&&state_!=EngineState::Stopped)
        return Result<void>::failure(ErrorCode::InvalidState,"Engine must be initialized or stopped before starting");
    state_=EngineState::Running; return Result<void>::success();
}
Result<void> Engine::stop() {
    if(state_!=EngineState::Running)
        return Result<void>::failure(ErrorCode::InvalidState,"Only a running engine can be stopped");
    state_=EngineState::Stopped; fixed_accumulator_=0.0; return Result<void>::success();
}
Result<void> Engine::shutdown() {
    if(state_==EngineState::Running||state_==EngineState::Shutdown||state_==EngineState::Created)
        return Result<void>::failure(ErrorCode::InvalidState,"Engine must be initialized and stopped before shutdown");
    active_scene_.reset(); state_=EngineState::Shutdown; return Result<void>::success();
}
Result<void> Engine::tick(double frame_delta_seconds) {
    if(state_!=EngineState::Running)
        return Result<void>::failure(ErrorCode::InvalidState,"Cannot tick an engine that is not running");
    if(!std::isfinite(frame_delta_seconds)||frame_delta_seconds<0.0)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Frame delta must be finite and non-negative");
    const double accepted=frame_delta_seconds>config_.maximum_frame_seconds
        ? config_.maximum_frame_seconds : frame_delta_seconds;
    frame_stats_.accepted_delta_seconds=accepted;
    frame_stats_.discarded_time_seconds=frame_delta_seconds-accepted;
    fixed_accumulator_+=accepted;
    std::uint32_t steps=0;
    while(fixed_accumulator_>=config_.fixed_step_seconds&&steps<config_.maximum_fixed_steps_per_frame) {
        // Physics, animation and deterministic simulation systems will be dispatched here.
        fixed_accumulator_-=config_.fixed_step_seconds; ++steps;
    }
    if(fixed_accumulator_>=config_.fixed_step_seconds) {
        const double whole=std::floor(fixed_accumulator_/config_.fixed_step_seconds);
        const double dropped=whole*config_.fixed_step_seconds;
        fixed_accumulator_-=dropped; frame_stats_.discarded_time_seconds+=dropped;
    }
    frame_stats_.fixed_steps=steps; ++frame_stats_.frame_index;
    return Result<void>::success();
}
} // namespace a3d
