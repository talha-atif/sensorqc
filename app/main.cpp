#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "Config.hpp"
#include "CsvParser.hpp"
#include "Errors.hpp"
#include "Issue.hpp"
#include "Stream.hpp"

#ifndef SENSORQC_VERSION
#define SENSORQC_VERSION "unknown"  // fallback if built without CMake
#endif

namespace {

constexpr int kExitClean = 0;
constexpr int kExitIssuesFound = 1;
constexpr int kExitError = 2;

void printUsage(std::ostream& out) {
    out << "Usage: sensorqc [options] <file.csv> [more.csv ...]\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    std::cout << "sensorqc " << SENSORQC_VERSION << '\n';

    const std::vector<std::string> files(argv + 1, argv + argc);
    if (files.empty()) {
        printUsage(std::cerr);
        return kExitError;
    }

    try {
        const sensorqc::CsvParser parser{sensorqc::ColumnLayout{}};
        sensorqc::StreamSet streams;
        std::vector<sensorqc::Issue> malformed;

        for (const std::string& file : files) {
            sensorqc::ParseResult result = parser.parseFile(file);
            streams.add(std::move(result.records));
            malformed.insert(malformed.end(), result.malformed.begin(), result.malformed.end());
        }

        std::cout << "Read " << files.size() << " file(s): " << streams.totalRecords()
                  << " records in " << streams.size() << " stream(s), " << malformed.size()
                  << " malformed row(s)\n";

        for (const auto& [id, stream] : streams) {
            std::cout << "  " << std::left << std::setw(12) << id << ": " << stream.size()
                      << " records\n";
        }
        for (const sensorqc::Issue& issue : malformed) {
            std::cout << "  " << issue.location.file << ':' << issue.location.line << ": "
                      << issue.detail << '\n';
        }

        return malformed.empty() ? kExitClean : kExitIssuesFound;
    } catch (const sensorqc::InputError& e) {
        std::cerr << "error: " << e.what() << '\n';
        return kExitError;
    } catch (const std::exception& e) {  // anything unexpected
        std::cerr << "internal error: " << e.what() << '\n';
        return kExitError;
    }
}