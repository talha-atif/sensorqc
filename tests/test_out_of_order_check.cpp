#include <cstdint>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "checks/OutOfOrderCheck.hpp"

using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::OutOfOrderCheck;
using sensorqc::Record;
using sensorqc::Stream;
using sensorqc::StreamConfig;

namespace {

// Sequence numbers in arrival order; line = position + 2, line 1 is the header.
std::vector<Issue> runCheck(const std::vector<std::uint64_t>& sequences) {
    Stream stream("IMU");
    std::size_t line = 2;
    for (const std::uint64_t sequence : sequences) {
        Record r;
        r.streamId = "IMU";
        r.sequence = sequence;
        r.timestamp = static_cast<std::int64_t>(sequence) * 10;
        r.values = {1.0};
        r.origin = {"test.csv", line++};
        stream.add(std::move(r));
    }
    std::vector<Issue> issues;
    OutOfOrderCheck{}.run(stream, StreamConfig{}, issues);
    return issues;
}

std::vector<std::uint64_t> sequencesOf(const std::vector<Issue>& issues) {
    std::vector<std::uint64_t> result;
    for (const Issue& issue : issues) {
        result.push_back(issue.sequenceFrom);
    }
    return result;
}

}  // namespace

TEST_CASE("OutOfOrderCheck: records in order have no issues") {
    CHECK(runCheck({1, 2, 3, 4}).empty());
}

TEST_CASE("OutOfOrderCheck: a late record is reported with its position") {
    const auto issues = runCheck({1, 2, 4, 3, 5});  // 3 arrives on line 5
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        const Issue& issue = issues[0];
        CHECK(issue.type == IssueType::OutOfOrder);
        CHECK(issue.streamId == "IMU");
        CHECK(issue.sequenceFrom == 3);
        CHECK(issue.timestamp == 30);
        CHECK(issue.location.line == 5);
        CHECK(issue.detail.find("after sequence 4") != std::string::npos);
    }
}

TEST_CASE("OutOfOrderCheck: every record below the maximum so far is late") {
    CHECK((sequencesOf(runCheck({1, 2, 5, 3, 4})) == std::vector<std::uint64_t>{3, 4}));
}

TEST_CASE("OutOfOrderCheck: a reversed stream reports all but the first record") {
    CHECK((sequencesOf(runCheck({3, 2, 1})) == std::vector<std::uint64_t>{2, 1}));
}

TEST_CASE("OutOfOrderCheck: a duplicate is not also out of order (decision 9)") {
    CHECK(runCheck({1, 2, 3, 2}).empty());
}

TEST_CASE("OutOfOrderCheck: only the first arrival of a late duplicate is reported") {
    CHECK((sequencesOf(runCheck({1, 3, 2, 2})) == std::vector<std::uint64_t>{2}));
}

TEST_CASE("OutOfOrderCheck: appends to existing issues") {
    Stream stream("IMU");
    for (const std::uint64_t sequence : {2u, 1u}) {
        Record r;
        r.streamId = "IMU";
        r.sequence = sequence;
        r.values = {1.0};
        stream.add(std::move(r));
    }
    std::vector<Issue> issues(1);
    OutOfOrderCheck{}.run(stream, StreamConfig{}, issues);
    CHECK(issues.size() == 2);
}