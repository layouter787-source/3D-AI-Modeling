#pragma once
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>
#include "a3d/core/result.hpp"
namespace a3d {
template <typename Tag>
struct ResourceHandle {
    static constexpr std::uint32_t invalid_index=std::numeric_limits<std::uint32_t>::max();
    std::uint32_t index{invalid_index},generation{0};
    constexpr bool valid() const noexcept { return index!=invalid_index&&generation!=0; }
    constexpr explicit operator bool() const noexcept { return valid(); }
    friend constexpr bool operator==(ResourceHandle a,ResourceHandle b) noexcept {
        return a.index==b.index&&a.generation==b.generation;
    }
    friend constexpr bool operator!=(ResourceHandle a,ResourceHandle b) noexcept { return !(a==b); }
};
// Single-thread-owned pool. Worker threads must publish decoded results to the engine thread.
template <typename T,typename Tag>
class ResourcePool {
public:
    using Handle=ResourceHandle<Tag>;
    Result<Handle> insert(T value) {
        std::uint32_t index=0;
        if(!free_indices_.empty()) { index=free_indices_.back(); free_indices_.pop_back(); }
        else {
            if(slots_.size()>=static_cast<std::size_t>(Handle::invalid_index))
                return Result<Handle>::failure(ErrorCode::CapacityExceeded,"Resource pool is full");
            index=static_cast<std::uint32_t>(slots_.size()); slots_.emplace_back();
        }
        Slot& slot=slots_[index]; slot.value=std::move(value); slot.alive=true; ++live_count_;
        return Result<Handle>::success(Handle{index,slot.generation});
    }
    Result<void> erase(Handle handle) {
        Slot* slot=resolve_slot(handle);
        if(!slot) return Result<void>::failure(ErrorCode::InvalidHandle,"Resource handle is stale or invalid");
        slot->value=T{}; slot->alive=false; ++slot->generation;
        if(slot->generation==0) slot->generation=1;
        free_indices_.push_back(handle.index); --live_count_;
        return Result<void>::success();
    }
    T* get(Handle handle) noexcept {
        Slot* slot=resolve_slot(handle); return slot?&slot->value:nullptr;
    }
    const T* get(Handle handle) const noexcept {
        const Slot* slot=resolve_slot(handle); return slot?&slot->value:nullptr;
    }
    std::size_t size() const noexcept { return live_count_; }
private:
    struct Slot { std::uint32_t generation{1}; bool alive{false}; T value{}; };
    Slot* resolve_slot(Handle h) noexcept {
        if(!h.valid()||h.index>=slots_.size()) return nullptr;
        Slot& s=slots_[h.index]; return s.alive&&s.generation==h.generation?&s:nullptr;
    }
    const Slot* resolve_slot(Handle h) const noexcept {
        if(!h.valid()||h.index>=slots_.size()) return nullptr;
        const Slot& s=slots_[h.index]; return s.alive&&s.generation==h.generation?&s:nullptr;
    }
    std::vector<Slot> slots_;
    std::vector<std::uint32_t> free_indices_;
    std::size_t live_count_{0};
};
} // namespace a3d
