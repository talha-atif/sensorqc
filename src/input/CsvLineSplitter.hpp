#pragma once

#include <string_view>
#include <vector>

namespace sensorqc {

/// Removes leading/trailing spaces, tabs, CR and LF.
[[nodiscard]] std::string_view trimWhitespace(std::string_view text) noexcept;

class CsvLineSplitter {
public:
    explicit CsvLineSplitter(char delimiter = ',') noexcept;

    [[nodiscard]] std::vector<std::string_view> split(std::string_view line) const;

    [[nodiscard]] char delimiter() const noexcept { return delimiter_; }

private:
    char delimiter_;
};

}  // namespace sensorqc