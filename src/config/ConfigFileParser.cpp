#include "config/ConfigFileParser.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>

#include "common/Errors.hpp"
#include "common/NumberParsing.hpp"
#include "input/CsvLineSplitter.hpp"  // trimWhitespace

namespace sensorqc {

namespace {

std::string_view streamSuffix(std::string_view key, std::string_view prefix) noexcept {
    if (key.size() > prefix.size() && key.substr(0, prefix.size()) == prefix) {
        return key.substr(prefix.size());
    }
    return {};
}

std::int64_t toInterval(std::string_view value) {
    const auto interval = parseNumber<std::int64_t>(value);
    if (!interval) {
        throw ConfigError("invalid sampling interval '" + std::string(value) +
                          "' (expected a whole number)");
    }
    return *interval;
}

double toGapFactor(std::string_view value) {
    const auto factor = parseNumber<double>(value);
    if (!factor || !std::isfinite(*factor)) {
        throw ConfigError("invalid gap factor '" + std::string(value) + "'");
    }
    return *factor;
}

std::string toColumnName(std::string_view value) {
    if (value.empty()) {
        throw ConfigError("column name must not be empty");
    }
    return std::string(value);
}

char toDelimiter(std::string_view value) {
    if (value == "tab") {
        return '\t';
    }
    if (value.size() != 1) {
        throw ConfigError("delimiter must be a single character or 'tab', got '" +
                          std::string(value) + "'");
    }
    return value.front();
}

}  // namespace

void applyConfigSetting(Config& config, std::string_view key, std::string_view value) {
    key = trimWhitespace(key);
    value = trimWhitespace(value);

    if (const auto stream = streamSuffix(key, "interval."); !stream.empty()) {
        config.streams[std::string(stream)].expectedInterval = toInterval(value);
        return;
    }
    if (const auto stream = streamSuffix(key, "gap_factor."); !stream.empty()) {
        config.streams[std::string(stream)].gapFactor = toGapFactor(value);
        return;
    }

    if (key == "gap_factor") {
        config.defaultGapFactor = toGapFactor(value);
    } else if (key == "column.stream") {
        config.columns.streamColumn = toColumnName(value);
    } else if (key == "column.sequence") {
        config.columns.sequenceColumn = toColumnName(value);
    } else if (key == "column.timestamp") {
        config.columns.timestampColumn = toColumnName(value);
    } else if (key == "delimiter") {
        config.columns.delimiter = toDelimiter(value);
    } else if (key == "time_unit") {
        if (value.empty()) {
            throw ConfigError("time_unit must not be empty");
        }
        config.timeUnit = std::string(value);
    } else {
        throw ConfigError("unknown setting '" + std::string(key) + "'");
    }
}

void ConfigFileParser::parseInto(std::istream& in, const std::string& sourceName,
                                 Config& config) const {
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        const std::string_view content =
            trimWhitespace(lineNumber == 1 ? stripUtf8Bom(line) : std::string_view(line));
        if (content.empty() || content.front() == '#') {
            continue;
        }

        const std::string where = sourceName + ":" + std::to_string(lineNumber) + ": ";
        const auto equals = content.find('=');
        if (equals == std::string_view::npos) {
            throw ConfigError(where + "expected 'key = value', got '" + std::string(content) + "'");
        }
        try {
            applyConfigSetting(config, content.substr(0, equals), content.substr(equals + 1));
        } catch (const ConfigError& e) {
            throw ConfigError(where + e.what());
        }
    }
}

void ConfigFileParser::parseFileInto(const std::string& path, Config& config) const {
    // Without this check a directory reads as an empty file and is silently accepted
    std::error_code error;
    if (std::filesystem::is_directory(path, error)) {
        throw ConfigError("configuration file '" + path + "' is a directory");
    }
    std::ifstream in(path);
    if (!in) {
        throw ConfigError("cannot open configuration file '" + path + "'");
    }
    parseInto(in, path, config);
}

}  // namespace sensorqc