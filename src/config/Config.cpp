#include "config/Config.hpp"

#include <string>

#include "common/Errors.hpp"

namespace sensorqc {

std::optional<double> StreamConfig::gapThreshold() const noexcept {
    if (!expectedInterval) {
        return std::nullopt;
    }
    return static_cast<double>(*expectedInterval) * gapFactor;
}

StreamConfig Config::forStream(std::string_view streamId) const {
    StreamConfig resolved;
    resolved.gapFactor = defaultGapFactor;

    if (const auto it = streams.find(streamId); it != streams.end()) {
        const StreamOverride& override = it->second;
        resolved.expectedInterval = override.expectedInterval;
        resolved.gapFactor = override.gapFactor.value_or(defaultGapFactor);
    }
    return resolved;
}

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw ConfigError(message);
    }
}

}  // namespace

void Config::validate() const {
    // < 1 flags every normal sample; huge factors make the threshold infinite
    const auto validFactor = [](double factor) {
        return factor >= kMinGapFactor && factor <= kMaxGapFactor;
    };
    require(validFactor(defaultGapFactor), "gap factor must be between 1 and 1000");

    for (const auto& [id, override] : streams) {
        if (override.expectedInterval) {
            require(*override.expectedInterval > 0,
                    "sampling interval of stream '" + id + "' must be greater than 0");
        }
        if (override.gapFactor) {
            require(validFactor(*override.gapFactor),
                    "gap factor of stream '" + id + "' must be between 1 and 1000");
        }
    }

    const ColumnLayout& c = columns;
    require(!c.streamColumn.empty() && !c.sequenceColumn.empty() && !c.timestampColumn.empty(),
            "column names must not be empty");
    require(c.streamColumn != c.sequenceColumn && c.streamColumn != c.timestampColumn &&
                c.sequenceColumn != c.timestampColumn,
            "stream, sequence and timestamp columns must have different names");
}

}  // namespace sensorqc