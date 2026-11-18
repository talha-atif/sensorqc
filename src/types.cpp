#include "types.hpp"

namespace sensorqc {

const char* issueTypeName(IssueType type) {
    switch (type) {
        case IssueType::MissingSequence: return "MISSING_SEQUENCE";
        case IssueType::TimingGap: return "TIMING_GAP";
        case IssueType::Duplicate: return "DUPLICATE";
        case IssueType::OutOfOrder: return "OUT_OF_ORDER";
        case IssueType::TimestampNotIncreasing: return "TIMESTAMP_NOT_INCREASING";
        case IssueType::MalformedRow: return "MALFORMED_ROW";
        case IssueType::StreamAbsent: return "STREAM_ABSENT";
        case IssueType::NoData: return "NO_DATA";
    }
    return "UNKNOWN";
}

const char* issueEvidence(IssueType type) {
    switch (type) {
        case IssueType::MissingSequence:
        case IssueType::Duplicate:
        case IssueType::OutOfOrder: return "sequence";
        case IssueType::TimingGap:
        case IssueType::TimestampNotIncreasing: return "timestamp";
        case IssueType::MalformedRow: return "format";
        case IssueType::StreamAbsent:
        case IssueType::NoData: return "input";
    }
    return "";
}

}  // namespace sensorqc