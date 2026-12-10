#include "TestHarness.hpp"
#include "domain/Record.hpp"

using sensorqc::Record;

namespace {

// Test helper: a typical 6-axis IMU record
Record makeImuRecord() {
    Record r;
    r.streamId = "IMU";
    r.sequence = 42;
    r.timestamp = 420;
    r.values = {0.01, -0.02, 9.81, 0.1, 0.0, -0.2};
    r.origin = {"imu.csv", 43};
    return r;
}

}  // namespace

TEST_CASE("Record: identical content on different lines is the same content") {
    const Record a = makeImuRecord();
    Record b = makeImuRecord();
    b.origin = {"other.csv", 99};

    CHECK(a.sameContentAs(b));
    CHECK(b.sameContentAs(a));  // the relation must be symmetric
}

TEST_CASE("Record: a record is the same content as itself") {
    const Record a = makeImuRecord();
    CHECK(a.sameContentAs(a));
}

TEST_CASE("Record: any differing field makes the content different") {
    const Record base = makeImuRecord();

    Record otherStream = base;
    otherStream.streamId = "ACOUSTIC";
    Record otherSeq = base;
    otherSeq.sequence = 43;
    Record otherTime = base;
    otherTime.timestamp = 421;
    Record otherValue = base;
    otherValue.values[2] = 9.80;
    Record fewerValues = base;
    fewerValues.values.pop_back();

    CHECK(!base.sameContentAs(otherStream));
    CHECK(!base.sameContentAs(otherSeq));
    CHECK(!base.sameContentAs(otherTime));
    CHECK(!base.sameContentAs(otherValue));
    CHECK(!base.sameContentAs(fewerValues));
}

TEST_CASE("Record: default-constructed record is zero-initialised") {
    const Record r{};
    CHECK(r.streamId.empty());
    CHECK(r.sequence == 0);
    CHECK(r.timestamp == 0);
    CHECK(r.values.empty());
    CHECK(r.origin.line == 0);
}