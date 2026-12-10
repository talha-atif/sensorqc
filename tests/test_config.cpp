#include <stdexcept>

#include "TestHarness.hpp"
#include "common/Errors.hpp"
#include "config/Config.hpp"

using sensorqc::Config;
using sensorqc::ConfigError;
using sensorqc::StreamConfig;
using sensorqc::StreamOverride;

// --- forStream ----------------------------------------------------------

TEST_CASE("Config: unknown stream gets the default factor and no interval") {
    const Config config;
    const StreamConfig resolved = config.forStream("UNKNOWN");

    CHECK(!resolved.expectedInterval.has_value());
    CHECK(resolved.gapFactor == sensorqc::kDefaultGapFactor);
    CHECK(!resolved.gapThreshold().has_value());  // no interval -> timing checks skipped
}

TEST_CASE("Config: a full per-stream override wins over the defaults") {
    Config config;
    config.streams["IMU"] = StreamOverride{10, 2.0};

    const StreamConfig resolved = config.forStream("IMU");
    CHECK(resolved.expectedInterval == 10);
    CHECK(resolved.gapFactor == 2.0);
}

TEST_CASE("Config: interval-only override still follows a changed global gap factor") {
    Config config;
    config.defaultGapFactor = 3.0;
    config.streams["IMU"] = StreamOverride{10, std::nullopt};

    const StreamConfig resolved = config.forStream("IMU");
    CHECK(resolved.expectedInterval == 10);
    CHECK(resolved.gapFactor == 3.0);
}

TEST_CASE("StreamConfig: gap threshold is interval times factor") {
    StreamConfig cfg;
    cfg.expectedInterval = 10;
    cfg.gapFactor = 1.5;

    CHECK(cfg.gapThreshold().has_value());
    CHECK(cfg.gapThreshold().value_or(0.0) == 15.0);  // exact: 10 * 1.5 is representable
}

// --- validate -----------------------------------------------------------

TEST_CASE("Config: default configuration is valid") {
    const Config config;
    CHECK_NOTHROW(config.validate());
}

TEST_CASE("Config: rejects a non-positive sampling interval") {
    Config zero;
    zero.streams["IMU"] = StreamOverride{0, std::nullopt};
    CHECK_THROWS(zero.validate(), ConfigError);

    Config negative;
    negative.streams["IMU"] = StreamOverride{-5, std::nullopt};
    CHECK_THROWS(negative.validate(), ConfigError);
}

TEST_CASE("Config: rejects a gap factor below 1.0 (global and per stream)") {
    Config global;
    global.defaultGapFactor = 0.5;
    CHECK_THROWS(global.validate(), ConfigError);

    Config perStream;
    perStream.streams["IMU"] = StreamOverride{10, 0.9};
    CHECK_THROWS(perStream.validate(), ConfigError);
}

TEST_CASE("Config: rejects empty or clashing column names") {
    Config empty;
    empty.columns.sequenceColumn = "";
    CHECK_THROWS(empty.validate(), ConfigError);

    Config clash;
    clash.columns.timestampColumn = clash.columns.sequenceColumn;
    CHECK_THROWS(clash.validate(), ConfigError);
}

TEST_CASE("Errors: ConfigError can be caught as std::runtime_error") {
    Config bad;
    bad.defaultGapFactor = 0.0;
    CHECK_THROWS(bad.validate(), std::runtime_error);
}
TEST_CASE("Config: rejects a gap factor above 1000 (global and per stream)") {
    Config global;
    global.defaultGapFactor = 1e308;
    CHECK_THROWS(global.validate(), ConfigError);

    Config perStream;
    perStream.streams["IMU"] = StreamOverride{10, 1000.5};
    CHECK_THROWS(perStream.validate(), ConfigError);

    Config limits;
    limits.defaultGapFactor = 1000.0;
    limits.streams["IMU"] = StreamOverride{10, 1.0};
    CHECK_NOTHROW(limits.validate());
}
