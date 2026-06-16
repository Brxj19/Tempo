#pragma once

#include <utility>
#include <variant>

namespace tempo::core {

template <typename T, typename E>
class Expected {
public:
    Expected(const T& value) : storage_(value) {}
    Expected(T&& value) : storage_(std::move(value)) {}
    Expected(const E& error) : storage_(error) {}
    Expected(E&& error) : storage_(std::move(error)) {}

    [[nodiscard]] bool hasValue() const {
        return std::holds_alternative<T>(storage_);
    }

    [[nodiscard]] explicit operator bool() const {
        return hasValue();
    }

    [[nodiscard]] T& value() {
        return std::get<T>(storage_);
    }

    [[nodiscard]] const T& value() const {
        return std::get<T>(storage_);
    }

    [[nodiscard]] E& error() {
        return std::get<E>(storage_);
    }

    [[nodiscard]] const E& error() const {
        return std::get<E>(storage_);
    }

private:
    std::variant<T, E> storage_;
};

}  // namespace tempo::core
