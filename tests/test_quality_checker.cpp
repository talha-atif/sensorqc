#include <algorithm>
#include <cstdint>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "TestHarness.hpp"
#include "analysis/QualityChecker.hpp"

using sensorqc::Config;
using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::IStreamCheck;
using sensorqc::QualityChecker;
using sensorqc::QualityReport;
using sensorqc::Record;
using sensorqc::Stream;
using sensorqc::StreamConfig;
using sensorqc::StreamOverride;
using sensorqc::StreamReport;
using sensorqc::StreamSet;

namespace {

Record makeRecord(const std::string& streamId, std::uint64_t sequence, std::int64_t timestamp) {
    Record r;
    r.streamId = streamId;
    r.sequence = sequence;
    r.timestamp = timestamp;
    r.values = {1.0};
    return r;
}

StreamSet makeStreams() {
    StreamSet set;
    set.add(makeRecord("IMU", 1, 0));
    set.add(makeRecord("ACOUSTIC", 1, 0));
    set.add(makeRecord("IMU", 2, 10));
    set.add(makeRecord("IMU", 4, 30));
    set.add(makeRecord("IMU", 3, 20));
    set.add(makeRecord("IMU", 5, 40));
    set.add(makeRecord("IMU", 5, 40));
    set.add(makeRecord("ACOUSTIC", 2, 50));
    set.add(makeRecord("IMU", 8, 70));
    set.add(makeRecord("IMU", 9, 120));
    set.add(makeRecord("ACOUSTIC", 3, 100));
    return set;
}

Config makeConfig() {
    Config config;
    config.streams["IMU"] = StreamOverride{10, std::nullopt};
    config.streams["ACOUSTIC"] = StreamOverride{50, std::nullopt};
    return config;
}

class FakeCheck final : public IStreamCheck {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "fake"; }
    void run(const Stream& stream, const StreamConfig& /*config*/,
             std::vector<Issue>& out) const override {
        Issue issue;
        issue.streamId = stream.id();
        issue.detail = "seen by fake";
        out.push_back(issue);
    }
};

}  // namespace

TEST_CASE("makeDefaultChecks: provides the four checks, each once") {
    const auto checks = sensorqc::makeDefaultChecks();
    CHECK(checks.size() == 4);

    std::set<std::string_view> names;
    for (const auto& check : checks) {
        CHECK(check != nullptr);
        if (check) {
            names.insert(check->name());
        }
    }
    CHECK((names ==
           std::set<std::string_view>{"sequence-gaps", "duplicates", "out-of-order", "timing"}));
}

TEST_CASE("QualityChecker: rejects a null check") {
    std::vector<std::unique_ptr<IStreamCheck>> checks;
    checks.push_back(nullptr);
    CHECK_THROWS(QualityChecker{std::move(checks)}, std::invalid_argument);
}

TEST_CASE("QualityChecker: runs every injected check on every stream") {
    std::vector<std::unique_ptr<IStreamCheck>> checks;
    checks.push_back(std::make_unique<FakeCheck>());
    const QualityChecker checker(std::move(checks));
    CHECK(checker.checkCount() == 1);

    const QualityReport report = checker.analyze(makeStreams(), makeConfig());
    CHECK(report.streams.size() == 2);
    for (const StreamReport& stream : report.streams) {
        CHECK(stream.issues.size() == 1);
        if (!stream.issues.empty()) {
            CHECK(stream.issues[0].streamId == stream.streamId);
        }
    }
}

TEST_CASE("QualityChecker: full analysis finds every known issue, per stream") {
    const QualityChecker checker(sensorqc::makeDefaultChecks());
    const QualityReport report = checker.analyze(makeStreams(), makeConfig());

    CHECK(report.streams.size() == 2);
    CHECK(report.totalRecords() == 11);
    CHECK(report.hasIssues());
    if (report.streams.size() != 2) {
        return;
    }

    // sorted by stream id
    const StreamReport& acoustic = report.streams[0];
    const StreamReport& imu = report.streams[1];
    CHECK(acoustic.streamId == "ACOUSTIC");
    CHECK(imu.streamId == "IMU");

    CHECK(acoustic.recordCount == 3);
    CHECK(acoustic.issues.empty());

    CHECK(imu.recordCount == 8);
    CHECK(imu.issues.size() == 5);
    CHECK(imu.countOf(IssueType::OutOfOrder) == 1);
    CHECK(imu.countOf(IssueType::DuplicateExact) == 1);
    CHECK(imu.countOf(IssueType::MissingSequence) == 1);
    CHECK(imu.sumOf(IssueType::MissingSequence) == 2);  // sequences 6 and 7
    CHECK(imu.countOf(IssueType::TimingGap) == 1);
    CHECK(imu.sumOf(IssueType::InferredMissing) == 4);  // round(50 / 10) - 1
}

TEST_CASE("QualityChecker: issues are sorted by sequence number") {
    const QualityChecker checker(sensorqc::makeDefaultChecks());
    const QualityReport report = checker.analyze(makeStreams(), makeConfig());
    for (const StreamReport& stream : report.streams) {
        CHECK(std::is_sorted(
            stream.issues.begin(), stream.issues.end(),
            [](const Issue& a, const Issue& b) { return a.sequenceFrom < b.sequenceFrom; }));
    }
}

TEST_CASE("QualityChecker: stream without interval skips timing but not sequence checks") {
    Config config;  // no intervals at all
    const QualityChecker checker(sensorqc::makeDefaultChecks());
    const QualityReport report = checker.analyze(makeStreams(), config);

    CHECK(report.streams.size() == 2);
    if (report.streams.size() == 2) {
        const StreamReport& imu = report.streams[1];
        CHECK(!imu.timingChecked());
        CHECK(imu.countOf(IssueType::MissingSequence) == 1);  // still found
        CHECK(imu.countOf(IssueType::InferredMissing) == 0);  // needs an interval
        CHECK(imu.countOf(IssueType::TimingGap) == 0);
    }
}

TEST_CASE("QualityReport: hasIssues is false when clean, true for file issues alone") {
    QualityReport report;
    report.streams.push_back(StreamReport{});
    CHECK(!report.hasIssues());

    report.fileIssues.push_back(Issue{});
    CHECK(report.hasIssues());
}
bool anyWarningContains(const QualityReport& report, const std::string& a, const std::string& b) {
    for (const std::string& warning : report.warnings) {
        if (warning.find(a) != std::string::npos && warning.find(b) != std::string::npos) {
            return true;
        }
    }
    return false;
}

TEST_CASE("QualityChecker: settings for a stream that is not in the data produce a warning") {
    Config config = makeConfig();
    config.streams["imu"] = StreamOverride{10, std::nullopt};
    config.streams["GPS"] = StreamOverride{100, std::nullopt};

    const QualityChecker checker(sensorqc::makeDefaultChecks());
    const QualityReport report = checker.analyze(makeStreams(), config);

    CHECK(report.warnings.size() == 2);
    CHECK(anyWarningContains(report, "'imu'", "did you mean 'IMU'"));
    CHECK(anyWarningContains(report, "'GPS'", "streams: ACOUSTIC, IMU"));
}

TEST_CASE("QualityChecker: settings that match the data produce no warning") {
    const QualityChecker checker(sensorqc::makeDefaultChecks());
    CHECK(checker.analyze(makeStreams(), makeConfig()).warnings.empty());
}

TEST_CASE("QualityChecker: the stream list in a warning is shortened for many streams") {
    StreamSet streams;
    for (int i = 0; i < 25; ++i) {
        streams.add(makeRecord("S" + std::to_string(100 + i), 1, 0));
    }
    Config config;
    config.streams["GPS"] = StreamOverride{10, std::nullopt};

    const QualityChecker checker(sensorqc::makeDefaultChecks());
    const QualityReport report = checker.analyze(streams, config);
    CHECK(report.warnings.size() == 1);
    CHECK(anyWarningContains(report, "streams: S100, S101,", "S109 and 15 more)"));
    CHECK(!anyWarningContains(report, "S110", "S110"));
}
