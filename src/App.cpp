#include "App.hpp"

#include <exception>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <utility>

#include "analysis/QualityChecker.hpp"
#include "analysis/QualityReport.hpp"
#include "common/Errors.hpp"
#include "config/CliParser.hpp"
#include "config/Config.hpp"
#include "domain/Stream.hpp"
#include "input/CsvParser.hpp"
#include "output/CsvIssueWriter.hpp"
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

void ensureExportIsNotAnInput(const Config& config) {
    if (!config.exportPath) {
        return;
    }
    const std::filesystem::path exportPath(*config.exportPath);
    const auto refuseIfSame = [&](const std::string& file, const std::string& kind) {
        std::error_code error;  // the error_code overload never throws
        if (std::filesystem::equivalent(exportPath, file, error)) {
            throw ConfigError("export file '" + *config.exportPath + "' is also the " + kind +
                              " ('" + file + "'); refusing to overwrite it");
        }
    };
    for (const std::string& input : config.inputFiles) {
        refuseIfSame(input, "input file");
    }
    for (const std::string& configFile : config.configFiles) {
        refuseIfSame(configFile, "configuration file");
    }
}

void exportIssues(const QualityReport& report, const std::string& path) {
    std::ofstream file(path);
    if (!file) {
        throw OutputError("cannot write export file '" + path + "'");
    }
    CsvIssueWriter{}.write(report, file);
    file.flush();
    // e.g. a full disk: the stream only reports the failure, nothing throws by itself
    if (!file) {
        throw OutputError("could not write all data to export file '" + path + "'");
    }
}

}  // namespace

std::string_view App::version() noexcept {
    return SENSORQC_VERSION;
}

ExitCode App::run(const std::vector<std::string>& args, std::ostream& out, std::ostream& err,
                  bool styledOutput) const {
    try {
        const CommandLine cli = CliParser{}.parse(args);
        if (cli.helpRequested) {
            out << "sensorqc " << version() << '\n' << CliParser::usage();
            return ExitCode::Clean;
        }

        ensureExportIsNotAnInput(cli.config);

        QualityReport report = analyzeFiles(cli.config);
        report.inputFiles = cli.config.inputFiles;

        TextReportOptions options;
        options.verbose = cli.config.verbose;
        options.timeUnit = cli.config.timeUnit;
        options.title = "sensorqc " + std::string(version());
        options.styled = styledOutput && cli.config.color;
        TextReportWriter{options}.write(report, out);

        if (cli.config.exportPath) {
            exportIssues(report, *cli.config.exportPath);
            out << "Irregularities exported to " << *cli.config.exportPath << '\n';
        }

        return report.hasIssues() ? ExitCode::IssuesFound : ExitCode::Clean;
    } catch (const ConfigError& e) {  // bad command line / config: show how to use it
        err << "error: " << e.what() << "\n\n" << CliParser::usage();
    } catch (const OutputError& e) {  // the export file cannot be written
        err << "error: " << e.what() << '\n';
    } catch (const InputError& e) {  // an input file is unusable
        err << "error: " << e.what() << '\n';
    } catch (const std::exception& e) {  // a bug: report it, never crash silently
        err << "internal error: " << e.what() << '\n';
    }
    return ExitCode::Error;
}

}  // namespace sensorqc