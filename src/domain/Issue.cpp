#include "domain/Issue.hpp"

namespace sensorqc {

std::string_view toString(IssueType type) noexcept {
    switch (type) {
        case IssueType::MissingSequence: return "missing_sequence";
        case IssueType::InferredMissing: return "inferred_missing";
        case IssueType::TimingGap: return "timing_gap";
        case IssueType::DuplicateExact: return "duplicate_exact";
        case IssueType::DuplicateConflict: return "duplicate_conflict";
        case IssueType::OutOfOrder: return "out_of_order";
        case IssueType::TimestampRegression: return "timestamp_regression";
        case IssueType::MalformedRow: return "malformed_row";
    }
    return "unknown";  // unreachable for valid values; keeps -Wreturn-type quiet
}

std::string_view label(IssueType type) noexcept {
    switch (type) {
        case IssueType::MissingSequence: return "Missing (confirmed by sequence)";
        case IssueType::InferredMissing: return "Missing (inferred from timestamps)";
        case IssueType::TimingGap: return "Timing gap (explained by missing sequences)";
        case IssueType::DuplicateExact: return "Duplicate (exact)";
        case IssueType::DuplicateConflict: return "Duplicate (conflicting data)";
        case IssueType::OutOfOrder: return "Out of order";
        case IssueType::TimestampRegression: return "Timestamp regression";
        case IssueType::MalformedRow: return "Malformed row";
    }
    return "Unknown";
}

}  // namespace sensorqc