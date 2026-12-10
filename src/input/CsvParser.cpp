#include "input/CsvParser.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <system_error>
#include <utility>

#include "common/Errors.hpp"
#include "common/NumberParsing.hpp"

namespace sensorqc {

namespace {

std::string_view stripUtf8Bom(std::string_view line) noexcept {
    constexpr std::string_view kBom = "\xEF\xBB\xBF";
    if (line.substr(0, kBom.size()) == kBom) {
        line.remove_prefix(kBom.size());
    }
    return line;
}

bool isBlankOrComment(std::string_view line) noexcept {
    const std::string_view content = trimWhitespace(line);
    return content.empty() || content.front() == '#';
}

}  // namespace

CsvParser::CsvParser(ColumnLayout layout)
    : layout_(std::move(layout)), splitter_(layout_.delimiter) {}

ParseResult CsvParser::parseFile(const std::string& path) const {
    // On Linux a directory can be "opened" and reads as empty, which would give a misleading error
    std::error_code error;
    if (std::filesystem::is_directory(path, error)) {
        throw InputError("'" + path + "' is a directory, not a CSV file");
    }
    std::ifstream in(path);
    if (!in) {
        throw InputError("cannot open input file '" + path + "'");
    }
    return parse(in, path);
}

ParseResult CsvParser::parse(std::istream& in, const std::string& sourceName) const {
    ParseResult result;
    std::optional<HeaderIndex> header;
    std::string line;
    std::size_t lineNumber = 0;
    std::size_t dataRows = 0;

    while (std::getline(in, line)) {
        ++lineNumber;
        std::string_view view = line;
        if (lineNumber == 1) {
            view = stripUtf8Bom(view);
        }
        if (isBlankOrComment(view)) {
            continue;
        }
        if (!header) {
            if (trimWhitespace(view).find('\r') != std::string_view::npos) {
                throw InputError("'" + sourceName +
                                 "' uses CR-only (classic Mac) line endings, which are not "
                                 "supported; convert it to LF or CRLF line endings");
            }
            header = parseHeader(view, sourceName);
            continue;
        }

        ++dataRows;
        const SourceLocation location{sourceName, lineNumber};
        RowResult row = parseRow(view, *header, location);
        if (row.record) {
            result.records.push_back(std::move(*row.record));
        } else {
            Issue issue;
            issue.type = IssueType::MalformedRow;
            issue.streamId = std::move(row.streamId);
            issue.location = location;
            issue.detail = std::move(row.error);
            result.malformed.push_back(std::move(issue));
        }
    }

    if (!header) {
        throw InputError("'" + sourceName + "' has no header line");
    }

    if (dataRows == 0) {
        throw InputError("'" + sourceName + "' has a header but no data rows");
    }
    return result;
}

CsvParser::HeaderIndex CsvParser::parseHeader(std::string_view line,
                                              const std::string& sourceName) const {
    const std::vector<std::string_view> columns = splitter_.split(line);

    const auto locate = [&](const std::string& name) {
        const auto matches = std::count(columns.begin(), columns.end(), name);
        if (matches == 0) {
            throw InputError("'" + sourceName + "': header has no column '" + name + "'");
        }
        if (matches > 1) {
            throw InputError("'" + sourceName + "': column '" + name +
                             "' appears more than once in the header");
        }
        const auto position = std::find(columns.begin(), columns.end(), name) - columns.begin();
        return static_cast<std::size_t>(position);
    };

    return HeaderIndex{locate(layout_.streamColumn), locate(layout_.sequenceColumn),
                       locate(layout_.timestampColumn)};
}

CsvParser::RowResult CsvParser::parseRow(std::string_view line, const HeaderIndex& header,
                                         const SourceLocation& location) const {
    const std::vector<std::string_view> fields = splitter_.split(line);
    RowResult result;

    if (header.stream < fields.size()) {
        result.streamId = std::string(fields[header.stream]);
    }

    const std::size_t required = std::max({header.stream, header.sequence, header.timestamp}) + 1;
    if (fields.size() < required) {
        result.error = "expected at least " + std::to_string(required) + " fields, found " +
                       std::to_string(fields.size());
        return result;
    }
    if (result.streamId.empty()) {
        result.error = "empty stream id";
        return result;
    }

    const auto sequence = parseNumber<std::uint64_t>(fields[header.sequence]);
    if (!sequence) {
        result.error = "invalid sequence number '" + std::string(fields[header.sequence]) + "'";
        return result;
    }
    const auto timestamp = parseNumber<std::int64_t>(fields[header.timestamp]);
    if (!timestamp) {
        result.error = "invalid timestamp '" + std::string(fields[header.timestamp]) + "'";
        return result;
    }

    Record record;
    record.streamId = result.streamId;
    record.sequence = *sequence;
    record.timestamp = *timestamp;
    record.origin = location;

    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i == header.stream || i == header.sequence || i == header.timestamp) {
            continue;
        }
        const auto value = parseNumber<double>(fields[i]);
        if (!value || !std::isfinite(*value)) {
            result.error = "invalid measurement value '" + std::string(fields[i]) + "' in column " +
                           std::to_string(i + 1);
            return result;
        }
        record.values.push_back(*value);
    }
    if (record.values.empty()) {
        result.error = "row has no measurement values";
        return result;
    }

    result.record = std::move(record);
    return result;
}

}  // namespace sensorqc