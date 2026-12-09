#include "checks/SequenceGapCheck.hpp"

#include <string>

#include "checks/SortedView.hpp"

namespace sensorqc {

namespace {

std::string describeRange(std::uint64_t from, std::uint64_t to) {
    if (from == to) {
        return "sequence " + std::to_string(from) + " never received";
    }
    return "sequences " + std::to_string(from) + "-" + std::to_string(to) + " never received (" +
           std::to_string(to - from + 1) + " records)";
}

}  // namespace

void SequenceGapCheck::run(const Stream& stream, const StreamConfig& /*config*/,
                           std::vector<Issue>& out) const {
    const std::vector<const Record*> sorted = uniqueSortedBySequence(stream);

    for (std::size_t i = 1; i < sorted.size(); ++i) {
        const Record& before = *sorted[i - 1];
        const Record& after = *sorted[i];
        // sorted and unique, so after.sequence > before.sequence: no underflow possible
        if (after.sequence - before.sequence <= 1) {
            continue;
        }

        Issue issue;
        issue.type = IssueType::MissingSequence;
        issue.streamId = stream.id();
        issue.sequenceFrom = before.sequence + 1;
        issue.sequenceTo = after.sequence - 1;
        issue.count = issue.sequenceTo - issue.sequenceFrom + 1;
        issue.timestamp = before.timestamp;  // last record received before the gap
        issue.location = after.origin;       // first record after the gap
        issue.detail = describeRange(issue.sequenceFrom, issue.sequenceTo);
        out.push_back(std::move(issue));
    }
}

}  // namespace sensorqc