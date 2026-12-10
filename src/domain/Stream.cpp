#include "domain/Stream.hpp"

#include <stdexcept>
#include <utility>

namespace sensorqc {

// --- Stream -------------------------------------------------------------

Stream::Stream(std::string id) : id_(std::move(id)) {}

void Stream::add(Record record) {
    if (record.streamId != id_) {
        throw std::invalid_argument("record of stream '" + record.streamId +
                                    "' cannot be added to stream '" + id_ + "'");
    }
    records_.push_back(std::move(record));
}

// --- StreamSet ----------------------------------------------------------

void StreamSet::add(Record record) {
    if (record.streamId.empty()) {
        throw std::invalid_argument("record has an empty stream id");
    }

    auto it = streams_.try_emplace(record.streamId, record.streamId).first;
    it->second.add(std::move(record));
}

void StreamSet::add(std::vector<Record> records) {
    for (Record& record : records) {
        add(std::move(record));
    }
}

const Stream* StreamSet::find(std::string_view id) const noexcept {
    const auto it = streams_.find(id);
    return it == streams_.end() ? nullptr : &it->second;
}

std::size_t StreamSet::totalRecords() const noexcept {
    std::size_t total = 0;
    for (const auto& [id, stream] : streams_) {
        total += stream.size();
    }
    return total;
}

}  // namespace sensorqc