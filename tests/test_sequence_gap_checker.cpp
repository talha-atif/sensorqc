#include <cstdint>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "checks/SequenceGapCheck.hpp"
#include "checks/SortedView.hpp"

using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::IStreamCheck;
using sensorqc::Record;
using sensorqc::SequenceGapCheck;
using sensorqc::Stream;
using sensorqc::StreamConfig;

namespace {

Stream makeStream(const std::vector<std::uint64_t>& sequences) {
    Stream stream("IMU");
    std::size_t line = 1;
    for (const std::uint64_t sequence : sequences) {
        Record r;
        r.streamId = "IMU";
        r.sequence = sequence;
        r.timestamp = static_cast<std::int64_t>(sequence) * 10;
        r.values = {1.0};
        r.origin = {"test.csv", line++};
        stream.add(std::move(r));
    }
    return stream;
}

std::vector<Issue> runCheck(const Stream& stream) {
    std::vector<Issue> issues;
    SequenceGapCheck{}.run(stream, StreamConfig{}, issues);
    return issues;
}

}  // namespace

TEST_CASE("SequenceGapCheck: contiguous sequence has no issues") {
    CHECK(runCheck(makeStream({1, 2, 3, 4, 5})).empty());
}

TEST_CASE("SequenceGapCheck: a single missing sequence number is reported") {
    const auto issues = runCheck(makeStream({1, 2, 4, 5}));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        const Issue& issue = issues[0];
        CHECK(issue.type == IssueType::MissingSequence);
        CHECK(issue.streamId == "IMU");
        CHECK(issue.sequenceFrom == 3);
        CHECK(issue.sequenceTo == 3);
        CHECK(issue.count == 1);
        CHECK(issue.timestamp == 20);     // last record before the gap (seq 2)
        CHECK(issue.location.line == 3);  // first record after the gap (seq 4)
        CHECK(!issue.detail.empty());
    }
}

TEST_CASE("SequenceGapCheck: a missing range is reported once with its size") {
    const auto issues = runCheck(makeStream({1, 2, 6}));
    CHECK(issues.size() == 1);
    if (issues.size() == 1) {
        CHECK(issues[0].sequenceFrom == 3);
        CHECK(issues[0].sequenceTo == 5);
        CHECK(issues[0].count == 3);
    }
}

TEST_CASE("SequenceGapCheck: several gaps are reported in sequence order") {
    const auto issues = runCheck(makeStream({1, 3, 4, 8}));
    CHECK(issues.size() == 2);
    if (issues.size() == 2) {
        CHECK(issues[0].sequenceFrom == 2);
        CHECK(issues[1].sequenceFrom == 5);
        CHECK(issues[1].sequenceTo == 7);
    }
}

TEST_CASE("SequenceGapCheck: a late (out-of-order) record fills its hole") {
    CHECK(runCheck(makeStream({1, 2, 4, 3, 5})).empty());
}

TEST_CASE("SequenceGapCheck: duplicates do not create gaps") {
    CHECK(runCheck(makeStream({1, 2, 2, 3})).empty());
}

TEST_CASE("SequenceGapCheck: records before the first received one are not reported") {
    // We cannot know whether the stream was meant to start at 0, 1 or 5.
    CHECK(runCheck(makeStream({5, 6, 7})).empty());
}

TEST_CASE("SequenceGapCheck: empty and single-record streams have no gaps") {
    CHECK(runCheck(makeStream({})).empty());
    CHECK(runCheck(makeStream({42})).empty());
}

TEST_CASE("SequenceGapCheck: appends to existing issues and works through the interface") {
    const SequenceGapCheck concrete;
    const IStreamCheck& check = concrete;  // used polymorphically, as QualityChecker will
    CHECK(!check.name().empty());

    std::vector<Issue> issues(1);  // one issue already present
    check.run(makeStream({1, 3}), StreamConfig{}, issues);
    CHECK(issues.size() == 2);  // contract: append, never clear
}

TEST_CASE("uniqueSortedBySequence: sorts and keeps the first arrival of duplicates") {
    const Stream stream = makeStream({2, 1, 2, 3});  // lines 1, 2, 3, 4
    const auto view = sensorqc::uniqueSortedBySequence(stream);

    CHECK(view.size() == 3);
    if (view.size() == 3) {
        CHECK(view[0]->sequence == 1);
        CHECK(view[1]->sequence == 2);
        CHECK(view[1]->origin.line == 1);
        CHECK(view[2]->sequence == 3);
    }
}