#pragma once
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace a3d {
enum class ErrorCode {
    InvalidArgument, InvalidHandle, InvalidState, NotFound,
    HierarchyCycle, CapacityExceeded, InternalError
};

struct EngineError {
    ErrorCode code{ErrorCode::InternalError};
    std::string message;
};

template <typename T>
class Result {
public:
    static Result success(T value) { return Result(std::move(value)); }
    static Result failure(ErrorCode code, std::string message) {
        return Result(EngineError{code, std::move(message)});
    }
    bool has_value() const noexcept { return std::holds_alternative<T>(storage_); }
    explicit operator bool() const noexcept { return has_value(); }
    T& value() {
        if (!has_value()) throw std::logic_error("Result has no value: " + error().message);
        return std::get<T>(storage_);
    }
    const T& value() const {
        if (!has_value()) throw std::logic_error("Result has no value: " + error().message);
        return std::get<T>(storage_);
    }
    T&& take_value() {
        if (!has_value()) throw std::logic_error("Result has no value: " + error().message);
        return std::move(std::get<T>(storage_));
    }
    const EngineError& error() const {
        if (has_value()) throw std::logic_error("Result has no error");
        return std::get<EngineError>(storage_);
    }
private:
    explicit Result(T value) : storage_(std::move(value)) {}
    explicit Result(EngineError error) : storage_(std::move(error)) {}
    std::variant<T, EngineError> storage_;
};

template <>
class Result<void> {
public:
    static Result success() { return Result(); }
    static Result failure(ErrorCode code, std::string message) {
        return Result(EngineError{code, std::move(message)});
    }
    bool has_value() const noexcept { return !error_.has_value(); }
    explicit operator bool() const noexcept { return has_value(); }
    const EngineError& error() const {
        if (!error_) throw std::logic_error("Result has no error");
        return *error_;
    }
private:
    Result() = default;
    explicit Result(EngineError error) : error_(std::move(error)) {}
    std::optional<EngineError> error_;
};
} // namespace a3d
