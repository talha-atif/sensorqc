#pragma once

#include <string_view>
#include <vector>

namespace sensorqc {

/// Removes leading/trailing spaces, tabs, CR and LF.
[[nodiscard]] std::string_view trimWhitespace(std::string_view text) noexcept;

// Removes a UTF-8 byte order mark (written by Excel and some editors) from the start of a line
[[nodiscard]] std::string_view stripUtf8Bom(std::string_view line) noexcept;

class CsvLineSplitter {
public:
    explicit CsvLineSplitter(char delimiter = ',') noexcept;

    [[nodiscard]] std::vector<std::string_view> split(std::string_view line) const;

    [[nodiscard]] char delimiter() const noexcept { return delimiter_; }

private:
    char delimiter_;
};

}  // namespace sensorqc