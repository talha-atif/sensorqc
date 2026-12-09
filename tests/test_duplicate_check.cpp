#include <cstdint>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "checks/DuplicateCheck.hpp"

using sensorqc::DuplicateCheck;
using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::Record;
using sensorqc::Stream;
using sensorqc::StreamConfig;

namespace {

Record makeRecord(std::uint64_t sequence, std::int64_t timestamp, double value, std::size_t line,
                  const std::string& file = "test.csv") {
    Record r;
    r.streamId = "IMU";
    r.sequence = sequence;
    r.timestamp = timestamp;
    r.values = {value, 9.81};
    r.origin = {file, line};
    return r;
}

std::vector<Issue> runCheck(const std::vector<Record>& records) {
    Stream stream("IMU");
    for (const Record& r : records) {
        stream.add(r);
    }
    std::vector<Issue> issues;
    DuplicateCheck{}.run(stream, StreamConfig{}, issues);
    return issues;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST_CASE("DuplicateCheck: unique sequence numbers have no issues") {
    CHECK(runCheck({makeRecord(1, 0, 0.1, 2), makeRecord(2, 10, 0.2, 3)}).empty());
}

TEST_CASE("DuplicateCheck: an identical repeat is an exact duplicate") {
    const auto issues =
        runCheck({makeRecord(1, 0, 0.1, 2), makeRecord(2, 10, 0.2, 3), makeRecord(2, 10, 0.2, 4)});
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        const Issue& issue = issues[0];
        CHECK(issue.type == IssueType::DuplicateExact);
        CHECK(issue.streamId == "IMU");
        CHECK(issue.sequenceFrom == 2);
        CHECK(issue.sequenceTo == 2);
        CHECK(issue.location.line == 4);
        CHECK(contains(issue.detail, "test.csv:3"));
    }
}

TEST_CASE("DuplicateCheck: same sequence with another timestamp is a conflict") {
    const auto issues = runCheck({makeRecord(5, 50, 0.1, 2), makeRecord(5, 55, 0.1, 3)});
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].type == IssueType::DuplicateConflict);
        CHECK(contains(issues[0].detail, "timestamp 50 vs 55"));
    }
}

TEST_CASE("DuplicateCheck: same sequence with other values is a conflict") {
    const auto issues = runCheck({makeRecord(5, 50, 0.1, 2), makeRecord(5, 50, 0.7, 3)});
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].type == IssueType::DuplicateConflict);
        CHECK(contains(issues[0].detail, "values"));
    }
}

TEST_CASE("DuplicateCheck: every repeat is compared with the FIRST occurrence") {
    const auto issues =
        runCheck({makeRecord(7, 70, 0.1, 2), makeRecord(7, 70, 0.9, 3), makeRecord(7, 70, 0.1, 4)});
    CHECK(issues.size() == 2);
    if (issues.size() == 2) {
        CHECK(issues[0].type == IssueType::DuplicateConflict);
        CHECK(issues[1].type == IssueType::DuplicateExact);
        CHECK(contains(issues[1].detail, "test.csv:2"));
    }
}

TEST_CASE("DuplicateCheck: a repeat in another file is still an exact duplicate") {
    // origin is ignored when comparing content
    const auto issues =
        runCheck({makeRecord(3, 30, 0.1, 5, "part1.csv"), makeRecord(3, 30, 0.1, 2, "part2.csv")});
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].type == IssueType::DuplicateExact);
        CHECK(issues[0].location.file == "part2.csv");
        CHECK(contains(issues[0].detail, "part1.csv:5"));
    }
}

TEST_CASE("DuplicateCheck: out-of-order records are not duplicates") {
    CHECK(runCheck({makeRecord(1, 0, 0.1, 2), makeRecord(3, 30, 0.3, 3), makeRecord(2, 20, 0.2, 4)})
              .empty());
}

TEST_CASE("DuplicateCheck: appends to existing issues") {
    Stream stream("IMU");
    stream.add(makeRecord(1, 0, 0.1, 2));
    stream.add(makeRecord(1, 0, 0.1, 3));

    std::vector<Issue> issues(1);
    DuplicateCheck{}.run(stream, StreamConfig{}, issues);
    CHECK(issues.size() == 2);
}