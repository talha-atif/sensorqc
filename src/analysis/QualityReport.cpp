#include "analysis/QualityReport.hpp"

#include <algorithm>

namespace sensorqc {

std::size_t StreamReport::countOf(IssueType type) const noexcept {
    const auto matches = std::count_if(issues.begin(), issues.end(),
                                       [type](const Issue& issue) { return issue.type == type; });
    return static_cast<std::size_t>(matches);
}

std::uint64_t StreamReport::sumOf(IssueType type) const noexcept {
    std::uint64_t total = 0;
    for (const Issue& issue : issues) {
        if (issue.type == type) {
            total += issue.count;
        }
    }
    return total;
}

std::size_t QualityReport::totalRecords() const noexcept {
    std::size_t total = 0;
    for (const StreamReport& stream : streams) {
        total += stream.recordCount;
    }
    return total;
}

bool QualityReport::hasIssues() const noexcept {
    if (!fileIssues.empty()) {
        return true;
    }
    return std::any_of(streams.begin(), streams.end(),
                       [](const StreamReport& stream) { return !stream.issues.empty(); });
}

}  // namespace sensorqc