#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "common/Errors.hpp"
#include "config/CliParser.hpp"

using sensorqc::CliParser;
using sensorqc::CommandLine;
using sensorqc::ConfigError;
using Args = std::vector<std::string>;

namespace {

CommandLine parse(const Args& args) {
    return CliParser{}.parse(args);
}

}  // namespace

TEST_CASE("CliParser: input files and per-stream intervals") {
    const CommandLine cli =
        parse({"--interval", "IMU=10", "a.csv", "--interval", "ACOUSTIC=50", "b.csv"});

    CHECK(!cli.helpRequested);
    CHECK((cli.config.inputFiles == Args{"a.csv", "b.csv"}));
    CHECK(cli.config.forStream("IMU").expectedInterval == 10);
    CHECK(cli.config.forStream("ACOUSTIC").expectedInterval == 50);
}

TEST_CASE("CliParser: gap factor, verbose, export and --set") {
    const CommandLine cli = parse({"--gap-factor", "2", "-v", "--export", "issues.csv", "--set",
                                   "column.sequence=seq", "data.csv"});

    CHECK(cli.config.defaultGapFactor == 2.0);
    CHECK(cli.config.verbose);
    CHECK(cli.config.exportPath == std::string("issues.csv"));
    CHECK(cli.config.columns.sequenceColumn == "seq");
}

TEST_CASE("CliParser: --help needs no input files") {
    CHECK(parse({"--help"}).helpRequested);
    CHECK(parse({"-h"}).helpRequested);
    CHECK(!CliParser::usage().empty());
}

TEST_CASE("CliParser: rejects unknown options, missing values and missing files") {
    CHECK_THROWS(parse({"--colour", "a.csv"}), ConfigError);
    CHECK_THROWS(parse({"a.csv", "--interval"}), ConfigError);         // value missing
    CHECK_THROWS(parse({"--interval", "IMU", "a.csv"}), ConfigError);  // no '='
    CHECK_THROWS(parse({"--interval", "=10", "a.csv"}), ConfigError);  // no stream name
    CHECK_THROWS(parse({"--verbose"}), ConfigError);                   // no input file
}

TEST_CASE("CliParser: the result is validated") {
    CHECK_THROWS(parse({"--interval", "IMU=0", "a.csv"}), ConfigError);
    CHECK_THROWS(parse({"--gap-factor", "0.5", "a.csv"}), ConfigError);
}

TEST_CASE("CliParser: command-line options override the --config file") {
    const auto path = std::filesystem::temp_directory_path() / "sensorqc_cli_test.cfg";
    {
        std::ofstream file(path);  // closed at the end of this block (RAII)
        file << "interval.IMU = 10\n"
                "interval.ACOUSTIC = 50\n";
    }

    const CommandLine cli = parse({"--interval", "IMU=20", "--config", path.string(), "a.csv"});
    std::filesystem::remove(path);

    CHECK(cli.config.forStream("IMU").expectedInterval == 20);
    CHECK(cli.config.forStream("ACOUSTIC").expectedInterval == 50);
}
TEST_CASE("CliParser: --no-color turns styled output off") {
    CHECK(parse({"a.csv"}).config.color);
    CHECK(!parse({"--no-color", "a.csv"}).config.color);
}

TEST_CASE("CliParser: an option value that looks like an option is rejected") {
    CHECK_THROWS(parse({"--export", "-v", "a.csv"}), ConfigError);
    CHECK_THROWS(parse({"--config", "--verbose", "a.csv"}), ConfigError);
    CHECK_THROWS(parse({"--gap-factor", "-1", "a.csv"}), ConfigError);  // a number: range error
    CHECK(parse({"--export", "out.csv", "a.csv"}).config.exportPath == std::string("out.csv"));
}

TEST_CASE("CliParser: --help wins over a broken command line or config file") {
    CHECK(parse({"--config", "no/such/file.cfg", "--help"}).helpRequested);
    CHECK(parse({"--bogus", "-h"}).helpRequested);
    CHECK(parse({"--interval", "IMU=0", "--help"}).helpRequested);
}
