#pragma once
#include <cstddef>
#include <memory>
#include <vector>
#include "a3d/core/result.hpp"
namespace a3d {
class EditCommand {
public:
    virtual ~EditCommand()=default;
    virtual const char* name() const noexcept=0;
    virtual Result<void> apply()=0;
    virtual Result<void> undo()=0;
};
// Owns applied commands. The cursor separates the applied prefix from the redo tail.
class CommandHistory {
public:
    explicit CommandHistory(std::size_t capacity=256):capacity_(capacity==0?1:capacity){}
    Result<void> execute(std::unique_ptr<EditCommand> command) {
        if(!command) return Result<void>::failure(ErrorCode::InvalidArgument,"Cannot execute a null edit command");
        const auto applied=command->apply();
        if(!applied) return applied;
        commands_.erase(commands_.begin()+static_cast<std::ptrdiff_t>(cursor_),commands_.end());
        commands_.push_back(std::move(command)); cursor_=commands_.size();
        if(commands_.size()>capacity_) { commands_.erase(commands_.begin()); --cursor_; }
        return Result<void>::success();
    }
    Result<void> undo() {
        if(!can_undo()) return Result<void>::failure(ErrorCode::NotFound,"There is no edit command to undo");
        const auto reverted=commands_[cursor_-1]->undo();
        if(!reverted) return reverted;
        --cursor_; return Result<void>::success();
    }
    Result<void> redo() {
        if(!can_redo()) return Result<void>::failure(ErrorCode::NotFound,"There is no edit command to redo");
        const auto applied=commands_[cursor_]->apply();
        if(!applied) return applied;
        ++cursor_; return Result<void>::success();
    }
    bool can_undo() const noexcept { return cursor_>0; }
    bool can_redo() const noexcept { return cursor_<commands_.size(); }
    std::size_t size() const noexcept { return commands_.size(); }
    std::size_t cursor() const noexcept { return cursor_; }
    void clear() noexcept { commands_.clear(); cursor_=0; }
private:
    std::vector<std::unique_ptr<EditCommand>> commands_;
    std::size_t cursor_{0},capacity_{256};
};
} // namespace a3d
