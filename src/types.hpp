#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sensorqc {

struct Record {
    std::string stream;          // "imu" or "acoustic"
    std::int64_t sequence = 0;   // sequence number from the sensor
    double timestamp = 0.0;      // in the unit of the timestamp column
    std::vector<double> values;  // all measurement columns, in file order
    std::string file;            // where the row came from, for the report
    std::size_t line = 0;        // 1-based line number in that file
};

enum class IssueType {
    MissingSequence,         // sequence numbers that never arrived
    TimingGap,               // more time passed than the sequence numbers explain
    Duplicate,               // a sequence number that was already seen
    OutOfOrder,              // a record that arrived after a higher sequence number
    TimestampNotIncreasing,  // timestamp stands still or goes back while seq advances
    MalformedRow,            // a row that could not be parsed
    StreamAbsent,            // a configured stream with no records at all
    NoData                   // a file with a header but no data rows
};

struct Issue {
    IssueType type{};
    std::string stream;              // empty for file-level problems
    bool hasSequence = false;        // false: the four fields below are not meaningful
    std::int64_t sequenceFirst = 0;  // affected sequence range (inclusive)
    std::int64_t sequenceLast = 0;
    double timeFirst = 0.0;  // timestamps around the issue
    double timeLast = 0.0;
    std::int64_t count = 0;  // records affected (an estimate for TimingGap)
    std::string file;
    std::size_t line = 0;
    std::string detail;  // short human-readable explanation
};

const char* issueTypeName(IssueType type);
const char* issueEvidence(IssueType type);

}  // namespace sensorqc