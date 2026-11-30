#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <type_traits>
#include <utility>
#include <vector>
#include "a3d/core/result.hpp"
#include "a3d/input/input_event.hpp"

namespace a3d {

// Thread-safe bounded queue. Platform callbacks enqueue; the engine thread drains.
class InputQueue {
public:
    explicit InputQueue(std::size_t capacity = 4096)
        : capacity_(capacity == 0 ? 1 : capacity) {}

    Result<std::uint64_t> push(InputPayload payload, std::uint64_t timestamp_ns) {
        if (!is_valid(payload))
            return Result<std::uint64_t>::failure(
                ErrorCode::InvalidArgument, "Input event contains invalid numeric values");
        std::lock_guard<std::mutex> lock(mutex_);
        if (events_.size() >= capacity_)
            return Result<std::uint64_t>::failure(
                ErrorCode::CapacityExceeded, "Input queue is full; drain events before enqueueing more");
        const std::uint64_t sequence = next_sequence_++;
        events_.push_back(InputEvent{sequence, timestamp_ns, std::move(payload)});
        return Result<std::uint64_t>::success(sequence);
    }

    std::vector<InputEvent> drain(std::size_t maximum_count = static_cast<std::size_t>(-1)) {
        std::vector<InputEvent> drained;
        std::lock_guard<std::mutex> lock(mutex_);
        const std::size_t count = events_.size() < maximum_count ? events_.size() : maximum_count;
        drained.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            drained.push_back(std::move(events_.front()));
            events_.pop_front();
        }
        return drained;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return events_.size();
    }
    std::size_t capacity() const noexcept { return capacity_; }

private:
    static bool is_valid(const InputPayload& payload) {
        return std::visit([](const auto& event) {
            using T = std::decay_t<decltype(event)>;
            if constexpr (std::is_same_v<T, PointerInput>) {
                return event.screen_position_pixels.is_finite() &&
                       event.screen_delta_pixels.is_finite() &&
                       std::isfinite(event.pressure) &&
                       event.pressure >= 0.0F && event.pressure <= 1.0F;
            } else if constexpr (std::is_same_v<T, ScrollInput>) {
                return event.scroll_delta.is_finite();
            } else {
                return true;
            }
        }, payload);
    }

    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::deque<InputEvent> events_;
    std::uint64_t next_sequence_{1};
};
} // namespace a3d
