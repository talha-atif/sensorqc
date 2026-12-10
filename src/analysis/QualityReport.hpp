#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "config/Config.hpp"
#include "domain/Issue.hpp"

namespace sensorqc {

// Result for one stream
struct StreamReport {
    std::string streamId;
    std::size_t recordCount = 0;
    StreamConfig config;
    std::vector<Issue> issues;

    // False when no interval was configured
    [[nodiscard]] bool timingChecked() const noexcept {
        return config.expectedInterval.has_value();
    }

    // Number of issues of this type
    [[nodiscard]] std::size_t countOf(IssueType type) const noexcept;

    // Sum of Issue::count for this type
    [[nodiscard]] std::uint64_t sumOf(IssueType type) const noexcept;
};

/// Result of a whole run.
struct QualityReport {
    std::vector<StreamReport> streams;    //  sorted by streamId
    std::vector<Issue> fileIssues;        //  MalformedRow issues from parsing
    std::vector<std::string> inputFiles;  //  the files that were read (shown in the report)
    std::vector<std::string> warnings;    //  configuration problems, e.g. unknown stream names

    [[nodiscard]] std::size_t totalRecords() const noexcept;
    [[nodiscard]] bool hasIssues() const noexcept;
};

}  // namespace sensorqc