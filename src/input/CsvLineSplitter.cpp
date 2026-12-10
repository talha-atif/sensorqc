#include "input/CsvLineSplitter.hpp"

namespace sensorqc {

std::string_view stripUtf8Bom(std::string_view line) noexcept {
    constexpr std::string_view kBom = "\xEF\xBB\xBF";
    if (line.substr(0, kBom.size()) == kBom) {
        line.remove_prefix(kBom.size());
    }
    return line;
}

std::string_view trimWhitespace(std::string_view text) noexcept {
    constexpr std::string_view kWhitespace = " \t\r\n";
    const auto first = text.find_first_not_of(kWhitespace);
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(kWhitespace);
    return text.substr(first, last - first + 1);
}

CsvLineSplitter::CsvLineSplitter(char delimiter) noexcept : delimiter_(delimiter) {}

std::vector<std::string_view> CsvLineSplitter::split(std::string_view line) const {
    std::vector<std::string_view> fields;
    std::size_t start = 0;
    while (true) {
        const std::size_t end = line.find(delimiter_, start);
        if (end == std::string_view::npos) {
            fields.push_back(trimWhitespace(line.substr(start)));  // last field
            return fields;
        }
        fields.push_back(trimWhitespace(line.substr(start, end - start)));
        start = end + 1;
    }
}

}  // namespace sensorqc