#pragma once

#include <charconv>
#include <optional>
#include <string_view>
#include <system_error>

namespace sensorqc {

template <typename T>
[[nodiscard]] std::optional<T> parseNumber(std::string_view text) noexcept {
    T value{};
    const char* const first = text.data();
    const char* const last = text.data() + text.size();
    const auto [end, error] = std::from_chars(first, last, value);
    if (error != std::errc{} || end != last) {
        return std::nullopt;
    }
    return value;
}

}  // namespace sensorqc