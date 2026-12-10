#pragma once

#include <vector>

#include "domain/Record.hpp"
#include "domain/Stream.hpp"

namespace sensorqc {

[[nodiscard]] std::vector<const Record*> uniqueSortedBySequence(const Stream& stream);

}  // namespace sensorqc