#include <string_view>
#include <vector>

#include "TestHarness.hpp"
#include "input/CsvLineSplitter.hpp"

using sensorqc::CsvLineSplitter;
using Fields = std::vector<std::string_view>;

TEST_CASE("Splitter: splits a simple line") {
    const CsvLineSplitter splitter;
    CHECK((splitter.split("IMU,1,0,9.81") == Fields{"IMU", "1", "0", "9.81"}));
}

TEST_CASE("Splitter: trims spaces, tabs and a trailing CR (Windows line ending)") {
    const CsvLineSplitter splitter;
    CHECK((splitter.split("  IMU ,\t1, 0 ,9.81\r") == Fields{"IMU", "1", "0", "9.81"}));
}

TEST_CASE("Splitter: keeps empty fields, including a trailing one") {
    const CsvLineSplitter splitter;
    CHECK((splitter.split("a,,b,") == Fields{"a", "", "b", ""}));
}

TEST_CASE("Splitter: supports a custom delimiter") {
    const CsvLineSplitter splitter(';');
    CHECK(splitter.delimiter() == ';');
    CHECK((splitter.split("IMU;1;0;1,5") == Fields{"IMU", "1", "0", "1,5"}));
}

TEST_CASE("Splitter: an empty line gives exactly one empty field") {
    const CsvLineSplitter splitter;
    CHECK((splitter.split("") == Fields{""}));
}

TEST_CASE("trimWhitespace: whitespace-only text becomes empty") {
    CHECK(sensorqc::trimWhitespace(" \t\r\n").empty());
    CHECK(sensorqc::trimWhitespace("  x  ") == "x");
}
TEST_CASE("stripUtf8Bom: removes the byte order mark only at the start") {
    CHECK(sensorqc::stripUtf8Bom("\xEF\xBB\xBFstream_id") == "stream_id");
    CHECK(sensorqc::stripUtf8Bom("stream_id") == "stream_id");
    CHECK(sensorqc::stripUtf8Bom("") == "");
}
