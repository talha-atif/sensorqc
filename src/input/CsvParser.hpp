#pragma once

#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/Config.hpp"
#include "input/CsvLineSplitter.hpp"
#include "domain/Issue.hpp"
#include "domain/Record.hpp"

namespace sensorqc {

struct ParseResult {
    std::vector<Record> records;
    std::vector<Issue> malformed;
};

class CsvParser {
public:
    explicit CsvParser(ColumnLayout layout);

    [[nodiscard]] ParseResult parse(std::istream& in, const std::string& sourceName) const;

    [[nodiscard]] ParseResult parseFile(const std::string& path) const;

private:
    struct HeaderIndex {
        std::size_t stream = 0;
        std::size_t sequence = 0;
        std::size_t timestamp = 0;
    };

    struct RowResult {
        std::optional<Record> record;
        std::string streamId;
        std::string error;
    };

    [[nodiscard]] HeaderIndex parseHeader(std::string_view line,
                                          const std::string& sourceName) const;
    [[nodiscard]] RowResult parseRow(std::string_view line, const HeaderIndex& header,
                                     const SourceLocation& location) const;

    ColumnLayout layout_;
    CsvLineSplitter splitter_;
};

}  // namespace sensorqc