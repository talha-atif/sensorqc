#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "TestHarness.hpp"
#include "checks/TimingGapCheck.hpp"

using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::Record;
using sensorqc::Stream;
using sensorqc::StreamConfig;
using sensorqc::TimingGapCheck;

namespace {

using SeqTime = std::pair<std::uint64_t, std::int64_t>;  // (sequence, timestamp)

StreamConfig makeConfig(std::int64_t interval, double factor = 1.5) {
    StreamConfig config;
    config.expectedInterval = interval;
    config.gapFactor = factor;
    return config;
}

// Records in arrival order
std::vector<Issue> runCheck(const std::vector<SeqTime>& records, const StreamConfig& config) {
    Stream stream("IMU");
    std::size_t line = 2;
    for (const auto& [sequence, timestamp] : records) {
        Record r;
        r.streamId = "IMU";
        r.sequence = sequence;
        r.timestamp = timestamp;
        r.values = {1.0};
        r.origin = {"test.csv", line++};
        stream.add(std::move(r));
    }
    std::vector<Issue> issues;
    TimingGapCheck{}.run(stream, config, issues);
    return issues;
}

}  // namespace

TEST_CASE("TimingGapCheck: skipped when the stream has no interval (decision 7)") {
    CHECK(runCheck({{1, 0}, {2, 10}, {3, 99999}}, StreamConfig{}).empty());
}

TEST_CASE("TimingGapCheck: regular sampling and small jitter have no issues") {
    CHECK(runCheck({{1, 0}, {2, 10}, {3, 20}, {4, 34}, {5, 40}}, makeConfig(10)).empty());
}

TEST_CASE("TimingGapCheck: gap with contiguous sequence is INFERRED missing") {
    const auto issues = runCheck({{1, 0}, {2, 10}, {3, 40}}, makeConfig(10));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        const Issue& issue = issues[0];
        CHECK(issue.type == IssueType::InferredMissing);
        CHECK(issue.streamId == "IMU");
        CHECK(issue.sequenceFrom == 2);
        CHECK(issue.sequenceTo == 3);
        CHECK(issue.count == 2);  // round(30 / 10) - 1
        CHECK(issue.timestamp == 10);
        CHECK(issue.location.line == 4);  // record after the gap
        CHECK(issue.detail.find("contiguous") != std::string::npos);
    }
}

TEST_CASE("TimingGapCheck: gap explained by missing sequences is only a TimingGap") {
    const auto issues = runCheck({{1, 0}, {2, 10}, {5, 40}}, makeConfig(10));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].type == IssueType::TimingGap);
        CHECK(issues[0].count == 2);  // sequences 3 and 4 (confirmed elsewhere)
    }
}

TEST_CASE("TimingGapCheck: more time missing than the sequence gap explains is inferred") {
    const auto issues = runCheck({{1, 0}, {2, 10}, {4, 60}}, makeConfig(10));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].type == IssueType::InferredMissing);
        CHECK(issues[0].count == 3);  // round(50 / 10) - 2
        CHECK(issues[0].detail.find("beyond the 1 confirmed") != std::string::npos);
    }
}

TEST_CASE("TimingGapCheck: timestamp standing still or going back is a regression") {
    const auto issues = runCheck({{1, 0}, {2, 10}, {3, 10}, {4, 5}}, makeConfig(10));
    CHECK(issues.size() == 2);
    for (const Issue& issue : issues) {
        CHECK(issue.type == IssueType::TimestampRegression);
    }
}

TEST_CASE("TimingGapCheck: out-of-order ARRIVAL does not create false gaps") {
    CHECK(runCheck({{1, 0}, {3, 20}, {2, 10}, {4, 30}}, makeConfig(10)).empty());
}

TEST_CASE("TimingGapCheck: a conflicting duplicate uses the first arrival") {
    CHECK(runCheck({{1, 0}, {2, 10}, {2, 500}, {3, 20}}, makeConfig(10)).empty());
}

TEST_CASE("TimingGapCheck: a reported gap estimates at least one missing record") {
    const auto issues = runCheck({{1, 0}, {2, 13}}, makeConfig(10, 1.2));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].type == IssueType::InferredMissing);
        CHECK(issues[0].count == 1);
    }
}

TEST_CASE("TimingGapCheck: per-stream gap factor changes what counts as a gap") {
    const std::vector<SeqTime> records{{1, 0}, {2, 10}, {3, 35}};
    CHECK(runCheck(records, makeConfig(10, 1.5)).size() == 1);
    CHECK(runCheck(records, makeConfig(10, 3.0)).empty());
}

TEST_CASE("TimingGapCheck: timestamps at the int64 limits do not overflow") {
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();

    // A huge jump FORWARD is a gap, never a regression
    const auto forward = runCheck({{1, kMin}, {2, kMax}}, makeConfig(10));
    CHECK(forward.size() == 1);
    if (forward.size() == 1) {
        CHECK(forward[0].type == IssueType::InferredMissing);
        CHECK(forward[0].count > 1000000000000000000ULL);
    }

    // A huge jump BACKWARD is a regression and must not be missed
    const auto backward = runCheck({{1, kMax}, {2, kMin}}, makeConfig(10));
    CHECK(backward.size() == 1);
    if (backward.size() == 1) {
        CHECK(backward[0].type == IssueType::TimestampRegression);
    }
}

TEST_CASE("TimingGapCheck: the estimate never exceeds the uint64 range") {
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    // interval 1: about 1.8e19 samples, more than any int64 could count
    const auto issues = runCheck({{1, kMin}, {2, kMax}}, makeConfig(1, 1.0));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].count >= 18000000000000000000ULL);
    }
}
