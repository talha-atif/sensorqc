#include "checks/TimingGapCheck.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

#include "checks/SortedView.hpp"

namespace sensorqc {

namespace {

Issue makeIssue(IssueType type, const std::string& streamId, const Record& before,
                const Record& after) {
    Issue issue;
    issue.type = type;
    issue.streamId = streamId;
    issue.sequenceFrom = before.sequence;
    issue.sequenceTo = after.sequence;
    issue.timestamp = before.timestamp;
    issue.location = after.origin;
    return issue;
}

std::uint64_t estimateUnexplained(double dt, double interval, std::uint64_t dseq) {
    constexpr double kTwoTo64 = 18446744073709551616.0;  // first value that no longer fits
    const double unexplained = std::round(dt / interval) - static_cast<double>(dseq);
    if (!(unexplained >= 1.0)) {
        return 1;  // a reported gap always means at least one record
    }
    if (unexplained >= kTwoTo64) {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return static_cast<std::uint64_t>(unexplained);
}

std::string describeGap(const Record& before, const Record& after, std::uint64_t dt,
                        std::int64_t interval) {
    return "time gap " + std::to_string(dt) + " between sequence " +
           std::to_string(before.sequence) + " and " + std::to_string(after.sequence) +
           " (expected " + std::to_string(interval) + " per record)";
}

}  // namespace

void TimingGapCheck::run(const Stream& stream, const StreamConfig& config,
                         std::vector<Issue>& out) const {
    if (!config.expectedInterval || *config.expectedInterval <= 0) {
        return;  // no (valid) interval: timing cannot be judged for this stream
    }
    const std::int64_t interval = *config.expectedInterval;
    const double intervalD = static_cast<double>(interval);
    const double singleThreshold = config.gapFactor * intervalD;

    const std::vector<const Record*> sorted = uniqueSortedBySequence(stream);

    for (std::size_t i = 1; i < sorted.size(); ++i) {
        const Record& before = *sorted[i - 1];
        const Record& after = *sorted[i];
        const std::uint64_t dseq = after.sequence - before.sequence;

        if (after.timestamp <= before.timestamp) {
            Issue issue = makeIssue(IssueType::TimestampRegression, stream.id(), before, after);
            issue.detail = "sequence " + std::to_string(after.sequence) + " has timestamp " +
                           std::to_string(after.timestamp) + ", not after sequence " +
                           std::to_string(before.sequence) + " (timestamp " +
                           std::to_string(before.timestamp) + ")";
            out.push_back(std::move(issue));
            continue;
        }

        const std::uint64_t dt = static_cast<std::uint64_t>(after.timestamp) -
                                 static_cast<std::uint64_t>(before.timestamp);
        const double dtD = static_cast<double>(dt);

        if (dtD <= singleThreshold) {
            continue;
        }

        const double explainedThreshold = singleThreshold * static_cast<double>(dseq);
        if (dtD > explainedThreshold) {
            Issue issue = makeIssue(IssueType::InferredMissing, stream.id(), before, after);
            issue.count = estimateUnexplained(dtD, intervalD, dseq);
            issue.detail =
                describeGap(before, after, dt, interval) + ": about " +
                std::to_string(issue.count) + " record(s) missing" +
                (dseq > 1 ? " beyond the " + std::to_string(dseq - 1) + " confirmed by sequence"
                          : " although the sequence is contiguous");
            out.push_back(std::move(issue));
        } else {
            Issue issue = makeIssue(IssueType::TimingGap, stream.id(), before, after);
            issue.count = dseq - 1;
            issue.detail = describeGap(before, after, dt, interval) + ", explained by " +
                           std::to_string(dseq - 1) + " missing sequence number(s)";
            out.push_back(std::move(issue));
        }
    }
}

}  // namespace sensorqc