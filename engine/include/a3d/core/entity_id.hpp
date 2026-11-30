#pragma once
#include <cstdint>
#include <limits>

namespace a3d {
struct EntityId {
    static constexpr std::uint32_t invalid_index = std::numeric_limits<std::uint32_t>::max();
    std::uint32_t index{invalid_index};
    std::uint32_t generation{0};

    constexpr bool valid() const noexcept { return index != invalid_index && generation != 0; }
    constexpr explicit operator bool() const noexcept { return valid(); }
    friend constexpr bool operator==(EntityId a, EntityId b) noexcept {
        return a.index == b.index && a.generation == b.generation;
    }
    friend constexpr bool operator!=(EntityId a, EntityId b) noexcept { return !(a == b); }
};
} // namespace a3d
