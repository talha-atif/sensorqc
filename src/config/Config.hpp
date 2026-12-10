#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sensorqc {

inline constexpr double kDefaultGapFactor = 1.5;
inline constexpr double kMinGapFactor = 1.0;
inline constexpr double kMaxGapFactor = 1000.0;

struct ColumnLayout {
    std::string streamColumn = "stream_id";
    std::string sequenceColumn = "sequence";
    std::string timestampColumn = "timestamp";
    char delimiter = ',';
};

struct StreamOverride {
    std::optional<std::int64_t> expectedInterval;
    std::optional<double> gapFactor;
};

struct StreamConfig {
    std::optional<std::int64_t> expectedInterval;
    double gapFactor = kDefaultGapFactor;

    [[nodiscard]] std::optional<double> gapThreshold() const noexcept;
};

struct Config {
    std::vector<std::string> inputFiles;
    std::vector<std::string> configFiles;  // files read with --config
    std::map<std::string, StreamOverride, std::less<>> streams;
    double defaultGapFactor = kDefaultGapFactor;
    ColumnLayout columns;
    std::string timeUnit = "ms";
    std::optional<std::string> exportPath;
    bool verbose = false;
    bool color = true;  // --no-color turns colours and symbols off

    [[nodiscard]] StreamConfig forStream(std::string_view streamId) const;

    void validate() const;
};

}  // namespace sensorqc