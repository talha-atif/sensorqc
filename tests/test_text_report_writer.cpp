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
using sensorqc::TextReportOptions;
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

std::string render(const QualityReport& report, bool verbose = false, bool styled = false) {
    TextReportOptions options;
    options.verbose = verbose;
    options.title = "sensorqc test";
    options.styled = styled;

    std::ostringstream out;
    const TextReportWriter writer(options);
    const IReportWriter& asInterface = writer;  // used polymorphically, as App does
    asInterface.write(report, out);
    return out.str();
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST_CASE("TextReportWriter: clean stream shows banner, settings and OK") {
    QualityReport report;
    report.inputFiles = {"imu.csv"};
    report.streams.push_back(makeStream("IMU", 20, true));
    const std::string text = render(report);

    CHECK(contains(text, "SENSOR DATA QUALITY REPORT"));
    CHECK(contains(text, "sensorqc test"));
    CHECK(contains(text, "Input    imu.csv"));
    CHECK(contains(text, "Records  20 in 1 stream | 0 malformed rows"));
    CHECK(contains(text, "== IMU ="));
    CHECK(contains(text, "20 records | expected every 10 ms | gap if > 15 ms"));
    CHECK(contains(text, "[+] OK"));
    CHECK(contains(text, "[+] RESULT: no irregularities found | 20 records in 1 stream"));
}

TEST_CASE("TextReportWriter: summary table has one row per stream and a legend") {
    QualityReport report;
    report.streams.push_back(makeProblemStream());
    const std::string text = render(report);

    CHECK(contains(text, "Stream  Records  Interval  Missing  Inferred  Duplicates  Late  Status"));
    CHECK(contains(text,
                   "IMU           8     10 ms        2        ~4           1     1  [x] 5 issues"));
    CHECK(contains(text, "Inferred = estimated from timestamps only"));
}

TEST_CASE("TextReportWriter: confirmed and inferred missing are separate lines") {
    QualityReport report;
    report.streams.push_back(makeProblemStream());
    const std::string text = render(report);

    CHECK(contains(text, "[x]  Confirmed by sequence      2 records in 1 range\n"));
    CHECK(contains(text, "[~]  Inferred from timestamps   ~4 records in 1 gap (estimate)\n"));
    CHECK(contains(text, "[i]  Gaps explained by missing  1\n"));
    CHECK(contains(text, "[~]  Duplicates                 1 exact, 0 conflicting\n"));
    CHECK(contains(text, "[~]  Out-of-order records       1\n"));
    CHECK(contains(text, "[x] RESULT: 5 issues in 1 of 1 stream\n"));
}

TEST_CASE("TextReportWriter: stream without interval says timing was skipped") {
    QualityReport report;
    report.streams.push_back(makeStream("ACOUSTIC", 4, false));
    const std::string text = render(report);

    CHECK(contains(text, "no interval configured, timing checks skipped"));
    CHECK(contains(text, "[-]  Inferred from timestamps   skipped (no interval)\n"));
    CHECK(contains(text, "[-]  Timing checks              skipped (no interval)\n"));
}

TEST_CASE("TextReportWriter: findings are listed only in verbose mode") {
    QualityReport report;
    report.streams.push_back(makeProblemStream());

    const std::string quiet = render(report, false);
    const std::string verbose = render(report, true);

    CHECK(!contains(quiet, "Findings"));
    CHECK(contains(quiet, "Run with --verbose"));
    CHECK(contains(verbose, "Findings"));
    CHECK(contains(verbose,
                   "> Missing (confirmed by sequence) | seq 6-7 | test.csv:9\n"
                   "      sequences 6-7 never received\n"));
    CHECK(!contains(verbose, "Run with --verbose"));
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
    CHECK(contains(text, "MALFORMED ROWS (skipped)"));
    CHECK(contains(text, "[x] data.csv:12  invalid timestamp 'x'"));
    CHECK(contains(text, "[x] RESULT: 1 malformed row\n"));
}

TEST_CASE("TextReportWriter: streams appear in report order") {
    QualityReport report;
    report.streams.push_back(makeStream("ACOUSTIC", 4, true));
    report.streams.push_back(makeStream("IMU", 20, true));
    const std::string text = render(report);

    const auto acoustic = text.find("== ACOUSTIC ");
    const auto imu = text.find("== IMU ");
    CHECK(acoustic != std::string::npos);
    CHECK(imu != std::string::npos);
    CHECK(acoustic < imu);
}

TEST_CASE("TextReportWriter: plain mode is pure ASCII, styled mode adds colour and symbols") {
    QualityReport report;
    report.streams.push_back(makeProblemStream());

    const std::string plain = render(report, true, false);
    bool ascii = true;
    for (const char c : plain) {
        ascii = ascii && static_cast<unsigned char>(c) < 128 && c != '\033';
    }
    CHECK(ascii);  // safe to redirect into files and pipes

    const std::string styled = render(report, true, true);
    CHECK(contains(styled, "\033["));  // ANSI colour codes
    CHECK(contains(styled, "✘"));
    CHECK(contains(styled, "━━"));
}

TEST_CASE("TextReportWriter: warnings are shown before the summary") {
    QualityReport report;
    report.streams.push_back(makeStream("IMU", 20, true));
    report.warnings.push_back("settings for stream 'imu' are not used");
    const std::string text = render(report);

    CHECK(contains(text, "WARNINGS"));
    CHECK(contains(text, "[~] settings for stream 'imu' are not used"));
    CHECK(text.find("WARNINGS") < text.find("SUMMARY"));
}

TEST_CASE("TextReportWriter: control characters from the data are shown, not executed") {
    QualityReport report;
    StreamReport stream = makeStream("IMU\x1b[2J", 1, true);
    Issue issue = makeIssue(IssueType::OutOfOrder, 1, 1, 1, "late\rrecord");
    issue.location = {"bad\x07name.csv", 3};
    stream.issues.push_back(issue);
    report.streams.push_back(stream);
    report.inputFiles = {"bad\x07name.csv"};

    const std::string text = render(report, true);
    CHECK(text.find('\x1b') == std::string::npos);
    CHECK(text.find('\a') == std::string::npos);
    CHECK(text.find('\r') == std::string::npos);
    CHECK(contains(text, "IMU\\x1b[2J"));
    CHECK(contains(text, "late\\x0drecord"));
    CHECK(contains(text, "bad\\x07name.csv:3"));
}

TEST_CASE("TextReportWriter: one record is written in the singular") {
    QualityReport report;
    report.streams.push_back(makeStream("IMU", 1, true));
    CHECK(contains(render(report), "RESULT: no irregularities found | 1 record in 1 stream"));
}

TEST_CASE("TextReportWriter: summary columns stay aligned for long ids and huge numbers") {
    QualityReport report;
    StreamReport huge = makeStream("A_VERY_LONG_STREAM_NAME", 18446744073709551615ULL, true);
    report.streams.push_back(huge);
    report.streams.push_back(makeStream("IMU", 5, true));
    const std::string text = render(report);

    const auto lineOf = [&text](const std::string& start) {
        const auto begin = text.find("\n  " + start);
        return text.substr(begin + 1, text.find('\n', begin + 1) - begin - 1);
    };
    const std::string headerLine = lineOf("Stream");
    const std::string hugeLine = lineOf("A_VERY_LONG_STREAM_NAME");
    const std::string imuLine = lineOf("IMU ");
    CHECK(headerLine.find("Status") == hugeLine.find("[+]"));
    CHECK(hugeLine.find("[+]") == imuLine.find("[+]"));
    CHECK(contains(hugeLine, "18446744073709551615"));
}

TEST_CASE("TextReportWriter: long malformed-row lists are shortened unless verbose") {
    QualityReport report;
    report.streams.push_back(makeStream("IMU", 3, true));
    for (std::size_t line = 2; line < 27; ++line) {  // 25 malformed rows
        Issue malformed;
        malformed.type = IssueType::MalformedRow;
        malformed.location = {"data.csv", line};
        malformed.detail = "invalid timestamp 'x'";
        report.fileIssues.push_back(malformed);
    }

    const std::string quiet = render(report, false);
    CHECK(contains(quiet, "data.csv:21  "));   // the 20th row is shown
    CHECK(!contains(quiet, "data.csv:22  "));  // the 21st is not
    CHECK(contains(quiet, "... and 5 more (use --verbose or --export to see all)"));
    CHECK(contains(quiet, "RESULT: 25 malformed rows"));

    const std::string verbose = render(report, true);
    CHECK(contains(verbose, "data.csv:26  "));
    CHECK(!contains(verbose, "... and"));
}
