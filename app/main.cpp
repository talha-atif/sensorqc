#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "CliParser.hpp"
#include "Config.hpp"
#include "CsvParser.hpp"
#include "Errors.hpp"
#include "Issue.hpp"
#include "QualityChecker.hpp"
#include "QualityReport.hpp"
#include "Stream.hpp"
#include "output/TextReportWriter.hpp"

#ifndef SENSORQC_VERSION
#define SENSORQC_VERSION "unknown"  // fallback if built without CMake
#endif

namespace {

constexpr int kExitClean = 0;
constexpr int kExitIssuesFound = 1;
constexpr int kExitError = 2;

}  // namespace

int main(int argc, char* argv[]) {
    std::cout << "sensorqc " << SENSORQC_VERSION << '\n';

    try {
        const std::vector<std::string> args(argv + 1, argv + argc);
        const sensorqc::CommandLine cli = sensorqc::CliParser{}.parse(args);
        if (cli.helpRequested) {
            std::cout << sensorqc::CliParser::usage();
            return kExitClean;
        }
        const sensorqc::Config& config = cli.config;

        const sensorqc::CsvParser parser{config.columns};
        sensorqc::StreamSet streams;
        std::vector<sensorqc::Issue> malformed;
        for (const std::string& file : config.inputFiles) {
            sensorqc::ParseResult result = parser.parseFile(file);
            streams.add(std::move(result.records));
            malformed.insert(malformed.end(), result.malformed.begin(), result.malformed.end());
        }

        const sensorqc::QualityChecker checker(sensorqc::makeDefaultChecks());
        sensorqc::QualityReport report = checker.analyze(streams, config);
        report.fileIssues = std::move(malformed);

        const sensorqc::TextReportWriter writer(config.verbose, config.timeUnit);
        writer.write(report, std::cout);

        return report.hasIssues() ? kExitIssuesFound : kExitClean;
    } catch (const sensorqc::ConfigError& e) {  // bad command line / config: show usage
        std::cerr << "error: " << e.what() << "\n\n" << sensorqc::CliParser::usage();
        return kExitError;
    } catch (const sensorqc::InputError& e) {
        std::cerr << "error: " << e.what() << '\n';
        return kExitError;
    } catch (const std::exception& e) {  // anything unexpected: report it
        std::cerr << "internal error: " << e.what() << '\n';
        return kExitError;
    }
}