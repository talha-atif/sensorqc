#include "App.hpp"

#include <exception>
#include <ostream>
#include <utility>

#include "CliParser.hpp"
#include "Config.hpp"
#include "CsvParser.hpp"
#include "Errors.hpp"
#include "QualityChecker.hpp"
#include "QualityReport.hpp"
#include "Stream.hpp"
#include "output/TextReportWriter.hpp"

#ifndef SENSORQC_VERSION
#define SENSORQC_VERSION "unknown"  // fallback if built without CMake
#endif

namespace sensorqc {

namespace {

QualityReport analyzeFiles(const Config& config) {
    const CsvParser parser{config.columns};
    StreamSet streams;
    std::vector<Issue> malformed;
    for (const std::string& file : config.inputFiles) {
        ParseResult result = parser.parseFile(file);  // throws InputError
        streams.add(std::move(result.records));
        malformed.insert(malformed.end(), result.malformed.begin(), result.malformed.end());
    }

    const QualityChecker checker(makeDefaultChecks());
    QualityReport report = checker.analyze(streams, config);
    report.fileIssues = std::move(malformed);
    return report;
}

}  // namespace

std::string_view App::version() noexcept {
    return SENSORQC_VERSION;
}

ExitCode App::run(const std::vector<std::string>& args, std::ostream& out,
                  std::ostream& err) const {
    out << "sensorqc " << version() << '\n';

    try {
        const CommandLine cli = CliParser{}.parse(args);
        if (cli.helpRequested) {
            out << CliParser::usage();
            return ExitCode::Clean;
        }

        const QualityReport report = analyzeFiles(cli.config);

        const TextReportWriter writer(cli.config.verbose, cli.config.timeUnit);
        writer.write(report, out);

        return report.hasIssues() ? ExitCode::IssuesFound : ExitCode::Clean;
    } catch (const ConfigError& e) {  // bad command line / config: show how to use it
        err << "error: " << e.what() << "\n\n" << CliParser::usage();
    } catch (const InputError& e) {  // an input file is unusable
        err << "error: " << e.what() << '\n';
    } catch (const std::exception& e) {  // a bug: report it, never crash silently
        err << "internal error: " << e.what() << '\n';
    }
    return ExitCode::Error;
}

}  // namespace sensorqc