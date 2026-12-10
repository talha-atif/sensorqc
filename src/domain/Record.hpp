#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sensorqc {

struct SourceLocation {
    std::string file;
    std::size_t line = 0;  // 0 = unknown
};

struct Record {
    std::string streamId;
    std::uint64_t sequence = 0;
    std::int64_t timestamp = 0;
    std::vector<double> values;
    SourceLocation origin;

    [[nodiscard]] bool sameContentAs(const Record& other) const noexcept;
};

}  // namespace sensorqc