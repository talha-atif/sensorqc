#include <sstream>
#include <string>

#include "TestHarness.hpp"
#include "common/Errors.hpp"
#include "config/ConfigFileParser.hpp"

using sensorqc::Config;
using sensorqc::ConfigError;
using sensorqc::ConfigFileParser;

namespace {

Config parseText(const std::string& text) {
    std::istringstream in(text);
    Config config;
    ConfigFileParser{}.parseInto(in, "test.cfg", config);
    return config;
}

std::string errorOf(const std::string& text) {
    try {
        (void)parseText(text);
    } catch (const ConfigError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("ConfigFileParser: reads every supported setting, comments and blank lines") {
    const Config config = parseText(
        "# sensor settings\n"
        "\n"
        "interval.IMU      = 10\n"
        "interval.ACOUSTIC = 50\n"
        "gap_factor        = 2.0\n"
        "gap_factor.IMU    = 3\n"
        "column.stream     = sensor\n"
        "column.sequence   = seq\n"
        "column.timestamp  = time_ms\n"
        "delimiter         = ;\n"
        "time_unit         = us\n");

    CHECK(config.forStream("IMU").expectedInterval == 10);
    CHECK(config.forStream("ACOUSTIC").expectedInterval == 50);
    CHECK(config.defaultGapFactor == 2.0);
    CHECK(config.forStream("IMU").gapFactor == 3.0);
    CHECK(config.forStream("ACOUSTIC").gapFactor == 2.0);
    CHECK(config.columns.streamColumn == "sensor");
    CHECK(config.columns.sequenceColumn == "seq");
    CHECK(config.columns.timestampColumn == "time_ms");
    CHECK(config.columns.delimiter == ';');
    CHECK(config.timeUnit == "us");
}

TEST_CASE("ConfigFileParser: 'tab' selects a tab delimiter") {
    CHECK(parseText("delimiter = tab\n").columns.delimiter == '\t');
}

TEST_CASE("ConfigFileParser: errors name the file and line") {
    const std::string message = errorOf(
        "interval.IMU = 10\n"
        "colour = blue\n");
    CHECK(message.find("test.cfg:2:") != std::string::npos);
    CHECK(message.find("unknown setting 'colour'") != std::string::npos);
}

TEST_CASE("ConfigFileParser: rejects lines and values it cannot understand") {
    CHECK(!errorOf("interval.IMU 10\n").empty());
    CHECK(!errorOf("interval.IMU = ten\n").empty());
    CHECK(!errorOf("interval.IMU = 1.5\n").empty());
    CHECK(!errorOf("interval. = 10\n").empty());
    CHECK(!errorOf("gap_factor = nan\n").empty());
    CHECK(!errorOf("delimiter = ;;\n").empty());
    CHECK(!errorOf("column.sequence = \n").empty());
}

TEST_CASE("ConfigFileParser: a missing file throws ConfigError") {
    Config config;
    CHECK_THROWS(ConfigFileParser{}.parseFileInto("no/such/file.cfg", config), ConfigError);
}
TEST_CASE("ConfigFileParser: a UTF-8 byte order mark at the start is ignored") {
    const Config config = parseText("\xEF\xBB\xBFinterval.IMU = 10\n");
    CHECK(config.forStream("IMU").expectedInterval == 10);
}
