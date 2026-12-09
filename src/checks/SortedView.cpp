#include "checks/SortedView.hpp"

#include <algorithm>

namespace sensorqc {

std::vector<const Record*> uniqueSortedBySequence(const Stream& stream) {
    std::vector<const Record*> view;
    view.reserve(stream.size());
    for (const Record& record : stream.records()) {
        view.push_back(&record);
    }

    std::stable_sort(view.begin(), view.end(),
                     [](const Record* a, const Record* b) { return a->sequence < b->sequence; });
    const auto newEnd = std::unique(view.begin(), view.end(), [](const Record* a, const Record* b) {
        return a->sequence == b->sequence;
    });
    view.erase(newEnd, view.end());
    return view;
}

}  // namespace sensorqc