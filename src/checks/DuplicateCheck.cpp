#include "checks/DuplicateCheck.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace sensorqc {

namespace {

std::string describeLocation(const SourceLocation& location) {
    return location.file + ":" + std::to_string(location.line);
}

std::string describeDifference(const Record& first, const Record& repeat) {
    if (first.timestamp != repeat.timestamp) {
        return "timestamp " + std::to_string(first.timestamp) + " vs " +
               std::to_string(repeat.timestamp);
    }
    return "different measurement values";
}

}  // namespace

void DuplicateCheck::run(const Stream& stream, const StreamConfig&, std::vector<Issue>& out) const {
    std::unordered_map<std::uint64_t, const Record*> firstSeen;
    firstSeen.reserve(stream.size());

    for (const Record& record : stream.records()) {
        const auto [it, inserted] = firstSeen.try_emplace(record.sequence, &record);
        if (inserted) {
            continue;
        }

        const Record& first = *it->second;
        const bool exact = record.sameContentAs(first);

        Issue issue;
        issue.type = exact ? IssueType::DuplicateExact : IssueType::DuplicateConflict;
        issue.streamId = stream.id();
        issue.sequenceFrom = record.sequence;
        issue.sequenceTo = record.sequence;
        issue.timestamp = record.timestamp;
        issue.location = record.origin;  // the REPEAT, where the problem is
        issue.detail = exact ? "exact copy of " + describeLocation(first.origin)
                             : "conflicts with " + describeLocation(first.origin) + " (" +
                                   describeDifference(first, record) + ")";
        out.push_back(std::move(issue));
    }
}

}  // namespace sensorqc