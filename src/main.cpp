#include <iostream>

#include "types.hpp"

int main() {
    using namespace sensorqc;

    Record record;
    record.stream = "imu";
    record.sequence = 1;
    record.timestamp = 1000;
    record.values = {0.02, -0.01, 9.81, 0.10, -0.05, 0.01};

    std::cout << "Record: stream " << record.stream << ", seq " << record.sequence << ", "
              << record.values.size() << " values\n";

    const IssueType type = IssueType::MissingSequence;
    std::cout << "Issue type " << issueTypeName(type) << " is based on " << issueEvidence(type)
              << " evidence\n";

    return 0;
}