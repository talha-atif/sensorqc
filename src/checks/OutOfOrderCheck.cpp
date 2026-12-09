#include "checks/OutOfOrderCheck.hpp"

#include <cstdint>
#include <string>
#include <unordered_set>

namespace sensorqc {

void OutOfOrderCheck::run(const Stream& stream, const StreamConfig& /*config*/,
                          std::vector<Issue>& out) const {
    std::unordered_set<std::uint64_t> seen;
    seen.reserve(stream.size());
    const Record* highest = nullptr;

    for (const Record& record : stream.records()) {
        if (!seen.insert(record.sequence).second) {
            continue;
        }

        if (highest != nullptr && record.sequence < highest->sequence) {
            Issue issue;
            issue.type = IssueType::OutOfOrder;
            issue.streamId = stream.id();
            issue.sequenceFrom = record.sequence;
            issue.sequenceTo = record.sequence;
            issue.timestamp = record.timestamp;
            issue.location = record.origin;
            issue.detail = "sequence " + std::to_string(record.sequence) +
                           " arrived after sequence " + std::to_string(highest->sequence) + " (" +
                           highest->origin.file + ":" + std::to_string(highest->origin.line) + ")";
            out.push_back(std::move(issue));
            continue;
        }
        highest = &record;
    }
}

}  // namespace sensorqc