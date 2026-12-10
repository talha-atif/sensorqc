#include <sstream>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "common/Errors.hpp"
#include "input/CsvParser.hpp"

using sensorqc::ColumnLayout;
using sensorqc::CsvParser;
using sensorqc::InputError;
using sensorqc::IssueType;
using sensorqc::ParseResult;

namespace {

ParseResult parseText(const std::string& text, ColumnLayout layout = {}) {
    std::istringstream in(text);
    return CsvParser(std::move(layout)).parse(in, "test.csv");
}

}  // namespace

TEST_CASE("Parser: reads records with multiple values and their line numbers") {
    const ParseResult result = parseText(
        "stream_id,sequence,timestamp,acc_x,acc_y,acc_z\n"
        "IMU,1,0,0.1,0.2,9.81\n"
        "IMU,2,10,0.1,0.3,9.80\n");
    CHECK(result.malformed.empty());
    CHECK(result.records.size() == 2);
    if (result.records.size() == 2) {
        const auto& first = result.records[0];
        CHECK(first.streamId == "IMU");
        CHECK(first.sequence == 1);
        CHECK(first.timestamp == 0);
        CHECK((first.values == std::vector<double>{0.1, 0.2, 9.81}));
        CHECK(first.origin.file == "test.csv");
        CHECK(first.origin.line == 2);
        CHECK(result.records[1].origin.line == 3);
    }
}

TEST_CASE("Parser: key columns may appear in any order") {
    const ParseResult result = parseText(
        "timestamp,value,sequence,stream_id\n"
        "100,5.5,7,IMU\n");
    CHECK(result.records.size() == 1);
    if (!result.records.empty()) {
        CHECK(result.records[0].streamId == "IMU");
        CHECK(result.records[0].sequence == 7);
        CHECK(result.records[0].timestamp == 100);
        CHECK((result.records[0].values == std::vector<double>{5.5}));
    }
}

TEST_CASE("Parser: custom column names and delimiter (adapting to real sensors)") {
    ColumnLayout layout;
    layout.streamColumn = "sensor";
    layout.sequenceColumn = "seq";
    layout.timestampColumn = "time_ms";
    layout.delimiter = ';';

    const ParseResult result = parseText(
        "sensor;seq;time_ms;loudness\n"
        "ACOUSTIC;1;0;0.45\n",
        layout);
    CHECK(result.malformed.empty());
    CHECK(result.records.size() == 1);
}

TEST_CASE("Parser: skips blank and comment lines, handles CRLF, keeps physical line numbers") {
    const ParseResult result = parseText(
        "# expected: no issues\n"
        "\n"
        "stream_id,sequence,timestamp,v\r\n"
        "IMU,1,0,1.0\r\n"
        "\n"
        "   \t\n"
        "IMU,2,10,2.0\r\n");
    CHECK(result.malformed.empty());
    CHECK(result.records.size() == 2);
    if (result.records.size() == 2) {
        CHECK(result.records[0].origin.line == 4);
        CHECK(result.records[1].origin.line == 7);
    }
}

TEST_CASE("Parser: mixed streams with different value counts under one header") {
    const ParseResult result = parseText(
        "stream_id,sequence,timestamp,v1,v2,v3\n"
        "IMU,1,0,0.1,0.2,9.81\n"
        "ACOUSTIC,1,0,0.45\n");
    CHECK(result.malformed.empty());
    CHECK(result.records.size() == 2);
    if (result.records.size() == 2) {
        CHECK(result.records[0].values.size() == 3);
        CHECK(result.records[1].values.size() == 1);
    }
}

TEST_CASE("Parser: malformed rows are reported with line numbers and parsing continues") {
    const ParseResult result = parseText(
        "stream_id,sequence,timestamp,v\n"
        "IMU,1,0,1.0\n"
        "IMU,abc,10,1.0\n"
        "IMU,-3,20,1.0\n"
        "IMU,4,x,1.0\n"
        "IMU,5,40,hello\n"
        "IMU,6,50\n"
        "IMU,7\n"
        ",8,70,1.0\n"
        "IMU,9,80,nan\n"
        "IMU,10,90,1.0\n");
    CHECK(result.records.size() == 2);
    CHECK(result.malformed.size() == 8);

    std::vector<std::size_t> lines;
    for (const auto& issue : result.malformed) {
        CHECK(issue.type == IssueType::MalformedRow);
        CHECK(!issue.detail.empty());
        CHECK(issue.location.file == "test.csv");
        lines.push_back(issue.location.line);
    }
    CHECK((lines == std::vector<std::size_t>{3, 4, 5, 6, 7, 8, 9, 10}));
    if (!result.malformed.empty()) {
        CHECK(result.malformed[0].streamId == "IMU");
    }
}

TEST_CASE("Parser: sequence numbers use the full 64-bit range; overflow is malformed") {
    const ParseResult result = parseText(
        "stream_id,sequence,timestamp,v\n"
        "IMU,18446744073709551615,0,1.0\n"
        "IMU,18446744073709551616,10,1.0\n");
    CHECK(result.records.size() == 1);
    CHECK(result.malformed.size() == 1);
}

TEST_CASE("Parser: a UTF-8 byte order mark before the header is ignored") {
    const ParseResult result = parseText(
        "\xEF\xBB\xBFstream_id,sequence,timestamp,v\n"
        "IMU,1,0,1.0\n");
    CHECK(result.records.size() == 1);
}

TEST_CASE("Parser: a header without a key column makes the file unusable") {
    CHECK_THROWS(parseText("stream_id,timestamp,v\nIMU,0,1.0\n"), InputError);
}

TEST_CASE("Parser: a key column that appears twice makes the file unusable") {
    CHECK_THROWS(parseText("stream_id,sequence,sequence,timestamp,v\n"), InputError);
}

TEST_CASE("Parser: empty input or comments only has no header") {
    CHECK_THROWS(parseText(""), InputError);
    CHECK_THROWS(parseText("# only a comment\n\n"), InputError);
}

TEST_CASE("Parser: a file that cannot be opened throws InputError") {
    const CsvParser parser{ColumnLayout{}};
    CHECK_THROWS(parser.parseFile("this/file/does/not/exist.csv"), InputError);
}

TEST_CASE("Parser: a header without any data rows makes the file unusable") {
    CHECK_THROWS(parseText("stream_id,sequence,timestamp,v\n"), InputError);
    CHECK_THROWS(parseText("stream_id,sequence,timestamp,v\n\n   \n"), InputError);
}

TEST_CASE("Parser: a file with only malformed rows is NOT empty: the rows are reported") {
    const ParseResult result = parseText("stream_id,sequence,timestamp,v\nIMU,x,0,1.0\n");
    CHECK(result.records.empty());
    CHECK(result.malformed.size() == 1);
}

TEST_CASE("Parser: CR-only (classic Mac) line endings are rejected, not read as one line") {
    CHECK_THROWS(parseText("stream_id,sequence,timestamp,v\rIMU,1,0,1.0\rIMU,2,10,1.0\r"),
                 InputError);
}

TEST_CASE("Parser: below the header a '#' row is data, never a silently skipped comment") {
    const ParseResult result = parseText(
        "# comment above the header\n"
        "stream_id,sequence,timestamp,v\n"
        "#IMU,1,0,1.0\n"
        "# a note\n");
    CHECK(result.records.size() == 1);
    if (!result.records.empty()) {
        CHECK(result.records[0].streamId == "#IMU");
    }
    CHECK(result.malformed.size() == 1);  // the note is reported, not dropped
    if (!result.malformed.empty()) {
        CHECK(result.malformed[0].location.line == 4);
    }
}
