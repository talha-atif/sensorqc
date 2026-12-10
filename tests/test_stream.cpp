#include <stdexcept>
#include <string>
#include <vector>

#include "domain/Stream.hpp"
#include "TestHarness.hpp"

using sensorqc::Record;
using sensorqc::Stream;
using sensorqc::StreamSet;

namespace {

Record makeRecord(const std::string& streamId, std::uint64_t sequence) {
    Record r;
    r.streamId = streamId;
    r.sequence = sequence;
    r.timestamp = static_cast<std::int64_t>(sequence) * 10;
    r.values = {1.0};
    return r;
}

}  // namespace

// --- Stream --------------------------------------------------------------

TEST_CASE("Stream: starts empty with the given id") {
    const Stream stream("IMU");
    CHECK(stream.id() == "IMU");
    CHECK(stream.empty());
    CHECK(stream.size() == 0);
}

TEST_CASE("Stream: keeps records in arrival order, not sorted") {
    Stream stream("IMU");
    stream.add(makeRecord("IMU", 3));
    stream.add(makeRecord("IMU", 1));
    stream.add(makeRecord("IMU", 2));

    const auto& records = stream.records();
    CHECK(records.size() == 3);
    CHECK(records[0].sequence == 3);
    CHECK(records[1].sequence == 1);
    CHECK(records[2].sequence == 2);
}

TEST_CASE("Stream: rejects a record of another stream") {
    Stream stream("IMU");
    CHECK_THROWS(stream.add(makeRecord("ACOUSTIC", 1)), std::invalid_argument);
    CHECK(stream.empty());  // a rejected record must not be stored
}

// --- StreamSet -----------------------------------------------------------

TEST_CASE("StreamSet: groups interleaved records by stream id") {
    StreamSet set;
    set.add(makeRecord("IMU", 1));
    set.add(makeRecord("ACOUSTIC", 1));
    set.add(makeRecord("IMU", 2));
    set.add(makeRecord("IMU", 3));
    set.add(makeRecord("ACOUSTIC", 2));

    CHECK(set.size() == 2);
    CHECK(set.totalRecords() == 5);

    const Stream* imu = set.find("IMU");
    const Stream* acoustic = set.find("ACOUSTIC");
    CHECK(imu != nullptr);
    CHECK(acoustic != nullptr);
    if (imu != nullptr && acoustic != nullptr) {
        CHECK(imu->size() == 3);
        CHECK(acoustic->size() == 2);
    }
}

TEST_CASE("StreamSet: iterates streams sorted by id (deterministic output)") {
    StreamSet set;
    set.add(makeRecord("IMU", 1));
    set.add(makeRecord("ACOUSTIC", 1));
    set.add(makeRecord("GPS", 1));

    std::vector<std::string> ids;
    for (const auto& [id, stream] : set) {
        ids.push_back(id);
    }
    CHECK((ids == std::vector<std::string>{"ACOUSTIC", "GPS", "IMU"}));
}

TEST_CASE("StreamSet: find returns nullptr for an unknown stream") {
    StreamSet set;
    set.add(makeRecord("IMU", 1));
    CHECK(set.find("ACOUSTIC") == nullptr);
}

TEST_CASE("StreamSet: rejects a record with an empty stream id") {
    StreamSet set;
    CHECK_THROWS(set.add(makeRecord("", 1)), std::invalid_argument);
    CHECK(set.empty());
}

TEST_CASE("StreamSet: adding a vector of records routes each one") {
    StreamSet set;
    set.add(
        std::vector<Record>{makeRecord("IMU", 1), makeRecord("ACOUSTIC", 1), makeRecord("IMU", 2)});
    CHECK(set.size() == 2);
    CHECK(set.totalRecords() == 3);
}