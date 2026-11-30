#pragma once

#include <cstdint>
#include <variant>
#include "a3d/math/vector2.hpp"

namespace a3d {
enum class PointerAction : std::uint8_t { Down, Move, Up, Cancel };

struct PointerInput {
    PointerAction action{PointerAction::Move};
    std::uint32_t pointer_id{0};
    Vec2 screen_position_pixels{};
    Vec2 screen_delta_pixels{};
    float pressure{1.0F};
    bool primary{true};
};
struct ScrollInput { Vec2 scroll_delta{}; };
struct KeyInput {
    std::uint32_t key_code{0};
    std::uint32_t modifiers{0};
    bool pressed{false};
    bool repeat{false};
};
using InputPayload = std::variant<PointerInput, ScrollInput, KeyInput>;
struct InputEvent {
    std::uint64_t sequence{0};
    std::uint64_t timestamp_ns{0};
    InputPayload payload;
};
} // namespace a3d
