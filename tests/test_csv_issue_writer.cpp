#include <sstream>
#include <string>

#include "TestHarness.hpp"
#include "output/CsvIssueWriter.hpp"

using sensorqc::CsvIssueWriter;
using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::QualityReport;
using sensorqc::StreamReport;

namespace {

const std::string kHeader =
    "stream,type,sequence_from,sequence_to,timestamp,count,file,line,detail\n";

std::string render(const QualityReport& report) {
    std::ostringstream out;
    CsvIssueWriter{}.write(report, out);
    return out.str();
}

}  // namespace

TEST_CASE("CsvIssueWriter: an empty report writes only the header") {
    CHECK(render(QualityReport{}) == kHeader);
}

TEST_CASE("CsvIssueWriter: one row per issue with machine-readable type names") {
    Issue issue;
    issue.type = IssueType::MissingSequence;
    issue.streamId = "IMU";
    issue.sequenceFrom = 6;
    issue.sequenceTo = 7;
    issue.timestamp = 40;
    issue.count = 2;
    issue.location = {"data.csv", 20};
    issue.detail = "sequences 6-7 never received (2 records)";

    StreamReport stream;
    stream.streamId = "IMU";
    stream.issues.push_back(issue);
    QualityReport report;
    report.streams.push_back(stream);

    CHECK(
        render(report) ==
        kHeader +
            "IMU,missing_sequence,6,7,40,2,data.csv,20,sequences 6-7 never received (2 records)\n");
}

TEST_CASE("CsvIssueWriter: malformed rows leave the sequence cells empty") {
    Issue malformed;
    malformed.type = IssueType::MalformedRow;
    malformed.location = {"data.csv", 12};
    malformed.detail = "invalid timestamp 'x'";

    QualityReport report;
    report.fileIssues.push_back(malformed);

    CHECK(render(report) == kHeader + ",malformed_row,,,,,data.csv,12,invalid timestamp 'x'\n");
}

TEST_CASE("csvField: quotes fields with commas, quotes or line breaks (RFC 4180)") {
    CHECK(sensorqc::csvField("plain") == "plain");
    CHECK(sensorqc::csvField("a, b") == "\"a, b\"");
    CHECK(sensorqc::csvField("say \"hi\"") == "\"say \"\"hi\"\"\"");
    CHECK(sensorqc::csvField("two\nlines") == "\"two\nlines\"");
    CHECK(sensorqc::csvField("").empty());
}