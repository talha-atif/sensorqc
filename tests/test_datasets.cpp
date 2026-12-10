// End-to-end tests (TR-05): run the real pipeline on the sample datasets in data/
// and prove that it finds EXACTLY the irregularities planted in each file.
#include <sstream>
#include <string>
#include <vector>

#include "App.hpp"
#include "config/Config.hpp"
#include "config/ConfigFileParser.hpp"
#include "input/CsvParser.hpp"
#include "analysis/QualityChecker.hpp"
#include "analysis/QualityReport.hpp"
#include "domain/Stream.hpp"
#include "TestHarness.hpp"

using sensorqc::App;
using sensorqc::ExitCode;
using sensorqc::IssueType;
using sensorqc::QualityReport;
using sensorqc::StreamReport;

#ifndef SENSORQC_DATA_DIR
#error "SENSORQC_DATA_DIR must be defined by CMake"
#endif

namespace {

std::string dataFile(const std::string& name) {
    return std::string(SENSORQC_DATA_DIR) + "/" + name;
}

QualityReport analyzeDataset(const std::string& name) {
    sensorqc::Config config;
    sensorqc::ConfigFileParser{}.parseFileInto(dataFile("sensorqc.cfg"), config);
    config.validate();

    sensorqc::ParseResult parsed = sensorqc::CsvParser{config.columns}.parseFile(dataFile(name));
    sensorqc::StreamSet streams;
    streams.add(std::move(parsed.records));

    const sensorqc::QualityChecker checker(sensorqc::makeDefaultChecks());
    QualityReport report = checker.analyze(streams, config);
    report.fileIssues = std::move(parsed.malformed);
    return report;
}

/// Streams are sorted by id: [0] = ACOUSTIC, [1] = IMU.
const StreamReport* findStream(const QualityReport& report, const std::string& id) {
    for (const StreamReport& stream : report.streams) {
        if (stream.streamId == id) {
            return &stream;
        }
    }
    return nullptr;
}

ExitCode runApp(const std::string& name) {
    std::ostringstream out;
    std::ostringstream err;
    return App{}.run({"--config", dataFile("sensorqc.cfg"), dataFile(name)}, out, err);
}

}  // namespace

TEST_CASE("Dataset 01 (normal): no irregularities, exit code Clean") {
    const QualityReport report = analyzeDataset("01_normal.csv");
    CHECK(report.streams.size() == 2);
    CHECK(report.totalRecords() == 24);
    CHECK(!report.hasIssues());

    const StreamReport* imu = findStream(report, "IMU");
    CHECK(imu != nullptr);
    if (imu != nullptr) {
        CHECK(imu->recordCount == 20);
        CHECK(imu->timingChecked());
    }
    CHECK(runApp("01_normal.csv") == ExitCode::Clean);
}

TEST_CASE("Dataset 02 (missing): confirmed and inferred gaps per stream") {
    const QualityReport report = analyzeDataset("02_missing.csv");
    CHECK(report.fileIssues.empty());

    const StreamReport* imu = findStream(report, "IMU");
    const StreamReport* acoustic = findStream(report, "ACOUSTIC");
    CHECK(imu != nullptr);
    CHECK(acoustic != nullptr);
    if (imu == nullptr || acoustic == nullptr) {
        return;
    }

    CHECK(imu->recordCount == 18);
    CHECK(imu->issues.size() == 3);
    CHECK(imu->countOf(IssueType::MissingSequence) == 1);
    CHECK(imu->sumOf(IssueType::MissingSequence) == 2);  // sequences 6-7
    CHECK(imu->countOf(IssueType::TimingGap) == 1);      // 5 -> 8, explained
    CHECK(imu->countOf(IssueType::InferredMissing) == 1);
    CHECK(imu->sumOf(IssueType::InferredMissing) == 3);  // 14 -> 15, +30 ms

    CHECK(acoustic->recordCount == 5);
    CHECK(acoustic->issues.size() == 3);
    CHECK(acoustic->sumOf(IssueType::MissingSequence) == 1);  // sequence 3
    CHECK(acoustic->countOf(IssueType::TimingGap) == 1);      // 2 -> 4, explained
    CHECK(acoustic->sumOf(IssueType::InferredMissing) == 2);  // 5 -> 6, +100 ms

    CHECK(runApp("02_missing.csv") == ExitCode::IssuesFound);
}

TEST_CASE("Dataset 03 (duplicates / out of order): exactly the planted records") {
    const QualityReport report = analyzeDataset("03_duplicates_out_of_order.csv");
    CHECK(report.fileIssues.empty());

    const StreamReport* imu = findStream(report, "IMU");
    const StreamReport* acoustic = findStream(report, "ACOUSTIC");
    CHECK(imu != nullptr);
    CHECK(acoustic != nullptr);
    if (imu == nullptr || acoustic == nullptr) {
        return;
    }

    CHECK(imu->recordCount == 22);
    CHECK(imu->issues.size() == 4);
    CHECK(imu->countOf(IssueType::DuplicateExact) == 1);     // sequence 5
    CHECK(imu->countOf(IssueType::DuplicateConflict) == 1);  // sequence 12
    CHECK(imu->countOf(IssueType::OutOfOrder) == 2);         // sequences 9 and 16
    // late records fill their slots: no false missing data or timing gaps
    CHECK(imu->countOf(IssueType::MissingSequence) == 0);
    CHECK(imu->countOf(IssueType::InferredMissing) == 0);
    CHECK(imu->countOf(IssueType::TimestampRegression) == 0);

    CHECK(acoustic->recordCount == 7);
    CHECK(acoustic->issues.size() == 2);
    CHECK(acoustic->countOf(IssueType::DuplicateExact) == 1);  // sequence 2
    CHECK(acoustic->countOf(IssueType::OutOfOrder) == 1);      // sequence 4

    CHECK(runApp("03_duplicates_out_of_order.csv") == ExitCode::IssuesFound);
}

TEST_CASE("Datasets: every IMU record keeps its six measurement values") {
    for (const std::string name :
         {"01_normal.csv", "02_missing.csv", "03_duplicates_out_of_order.csv"}) {
        sensorqc::ParseResult parsed =
            sensorqc::CsvParser{sensorqc::ColumnLayout{}}.parseFile(dataFile(name));
        for (const sensorqc::Record& record : parsed.records) {
            CHECK(record.values.size() == (record.streamId == "IMU" ? 6u : 2u));
        }
    }
}