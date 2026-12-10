#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "domain/Record.hpp"

namespace sensorqc {

enum class IssueType {
    MissingSequence,      // a sequence number was never seen
    InferredMissing,      // large timestamp gap while sequence numbers are contiguous
    TimingGap,            // large timestamp gap already explained by missing sequences
    DuplicateExact,       // same sequence number
    DuplicateConflict,    // same sequence number, different timestamp or values
    OutOfOrder,           // sequence lower than the highest seen so far
    TimestampRegression,  // sequence increases but the timestamp does not
    MalformedRow,         // the CSV row could not be parsed
};

inline constexpr std::array<IssueType, 8> kAllIssueTypes{
    IssueType::MissingSequence,     IssueType::InferredMissing,   IssueType::TimingGap,
    IssueType::DuplicateExact,      IssueType::DuplicateConflict, IssueType::OutOfOrder,
    IssueType::TimestampRegression, IssueType::MalformedRow,
};

[[nodiscard]] std::string_view toString(IssueType type) noexcept;

[[nodiscard]] std::string_view label(IssueType type) noexcept;

struct Issue {
    IssueType type = IssueType::MalformedRow;
    std::string streamId;            // empty if the stream is unknown
    std::uint64_t sequenceFrom = 0;  // first sequence affected
    std::uint64_t sequenceTo = 0;    // last sequence affected
    std::int64_t timestamp = 0;      // timestamp where the issue occurs
    std::uint64_t count = 1;         // how many samples
    SourceLocation location;         // CSV file and line, if the issue belongs to one row
    std::string detail;              // human-readable explanation
};

}  // namespace sensorqc