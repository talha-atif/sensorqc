#pragma once

#include <vector>

#include "Record.hpp"
#include "Stream.hpp"

namespace sensorqc {

[[nodiscard]] std::vector<const Record*> uniqueSortedBySequence(const Stream& stream);

}  // namespace sensorqc