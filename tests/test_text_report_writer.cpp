#include <cstdint>
#include <sstream>
#include <string>

#include "TestHarness.hpp"
#include "output/TextReportWriter.hpp"

using sensorqc::IReportWriter;
using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::QualityReport;
using sensorqc::StreamReport;
using sensorqc::TextReportWriter;

namespace {

StreamReport makeStream(const std::string& id, std::size_t records, bool withInterval) {
    StreamReport stream;
    stream.streamId = id;
    stream.recordCount = records;
    if (withInterval) {
        stream.config.expectedInterval = 10;  // gap factor stays 1.5 -> threshold 15
    }
    return stream;
}

Issue makeIssue(IssueType type, std::uint64_t from, std::uint64_t to, std::uint64_t count,
                const std::string& detail) {
    Issue issue;
    issue.type = type;
    issue.streamId = "IMU";
    issue.sequenceFrom = from;
    issue.sequenceTo = to;
    issue.count = count;
    issue.detail = detail;
    issue.location = {"test.csv", 9};
    return issue;
}

/// IMU with one issue of each main kind
StreamReport makeProblemStream() {
    StreamReport imu = makeStream("IMU", 8, true);
    imu.issues = {
        makeIssue(IssueType::OutOfOrder, 3, 3, 1, "sequence 3 arrived after sequence 4"),
        makeIssue(IssueType::TimingGap, 5, 8, 2, "time gap 30, explained"),
        makeIssue(IssueType::DuplicateExact, 5, 5, 1, "exact copy of test.csv:7"),
        makeIssue(IssueType::MissingSequence, 6, 7, 2, "sequences 6-7 never received"),
        makeIssue(IssueType::InferredMissing, 8, 9, 4, "about 4 record(s) missing"),
    };
    return imu;
}

std::string render(const QualityReport& report, bool verbose = false) {
    std::ostringstream out;
    const TextReportWriter writer(verbose, "ms");
    const IReportWriter& asInterface = writer;  // used polymorphically, as App will
    asInterface.write(report, out);
    return out.str();
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST_CASE("TextReportWriter: clean stream shows its settings and OK") {
    QualityReport report;
    report.streams.push_back(makeStream("IMU", 20, true));
    const std::string text = render(report);

    CHECK(contains(text, "Records: 20 in 1 stream, 0 malformed rows"));
    CHECK(contains(text, "--- Stream IMU ---"));
    CHECK(contains(text, ": 20\n"));
    CHECK(contains(text, "10 ms (gap if > 15 ms)"));
    CHECK(contains(text, ": OK\n"));
    CHECK(contains(text, "Overall: no irregularities found"));
}

TEST_CASE("TextReportWriter: confirmed and inferred missing are separate lines") {
    QualityReport report;
    report.streams.push_back(makeProblemStream());
    const std::string text = render(report);

    CHECK(contains(text, "Missing, CONFIRMED (sequence)  : 2 records in 1 range\n"));
    CHECK(contains(text, "Missing, INFERRED (timestamps) : ~4 records in 1 gap\n"));
    CHECK(contains(text, "Timing gaps (explained)        : 1\n"));
    CHECK(contains(text, "1 exact, 0 conflicting"));
    CHECK(contains(text, "Out-of-order records           : 1\n"));
    CHECK(contains(text, ": 5 issues\n"));
    CHECK(contains(text, "Overall: 5 issues in streams, 0 malformed rows"));
}

TEST_CASE("TextReportWriter: stream without interval says timing was skipped") {
    QualityReport report;
    report.streams.push_back(makeStream("ACOUSTIC", 4, false));
    const std::string text = render(report);

    CHECK(contains(text, "not configured - timing checks skipped"));
    CHECK(contains(text, "Missing, INFERRED (timestamps) : n/a\n"));
}

TEST_CASE("TextReportWriter: details are listed only in verbose mode") {
    QualityReport report;
    report.streams.push_back(makeProblemStream());

    const std::string quiet = render(report, false);
    const std::string verbose = render(report, true);

    CHECK(!contains(quiet, "Details:"));
    CHECK(contains(verbose, "Details:"));
    CHECK(contains(verbose,
                   "- Missing (confirmed by sequence): sequences 6-7 never received [test.csv:9]"));
}

TEST_CASE("TextReportWriter: malformed rows are always listed with their location") {
    QualityReport report;
    report.streams.push_back(makeStream("IMU", 3, true));
    Issue malformed;
    malformed.type = IssueType::MalformedRow;
    malformed.location = {"data.csv", 12};
    malformed.detail = "invalid timestamp 'x'";
    report.fileIssues.push_back(malformed);

    const std::string text = render(report);
    CHECK(contains(text, "--- Malformed rows (skipped) ---"));
    CHECK(contains(text, "data.csv:12  invalid timestamp 'x'"));
    CHECK(contains(text, "Overall: 0 issues in streams, 1 malformed row"));
}

TEST_CASE("TextReportWriter: streams appear in report order") {
    QualityReport report;
    report.streams.push_back(makeStream("ACOUSTIC", 4, true));
    report.streams.push_back(makeStream("IMU", 20, true));
    const std::string text = render(report);

    const auto acoustic = text.find("--- Stream ACOUSTIC ---");
    const auto imu = text.find("--- Stream IMU ---");
    CHECK(acoustic != std::string::npos);
    CHECK(imu != std::string::npos);
    CHECK(acoustic < imu);
}