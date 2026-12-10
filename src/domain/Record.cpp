#include "domain/Record.hpp"

namespace sensorqc {

bool Record::sameContentAs(const Record& other) const noexcept {
    return streamId == other.streamId && sequence == other.sequence &&
           timestamp == other.timestamp && values == other.values;
}

}  // namespace sensorqc