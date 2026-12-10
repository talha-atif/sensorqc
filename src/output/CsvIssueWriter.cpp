#include "output/CsvIssueWriter.hpp"

#include <ostream>

namespace sensorqc {

namespace {

void writeRow(const Issue& issue, std::ostream& out) {
    out << csvField(issue.streamId) << ',' << toString(issue.type) << ',';

    if (issue.type != IssueType::MalformedRow) {
        out << issue.sequenceFrom << ',' << issue.sequenceTo << ',' << issue.timestamp << ','
            << issue.count;
    } else {
        out << ",,,";
    }

    out << ',' << csvField(issue.location.file) << ',';
    if (issue.location.line != 0) {
        out << issue.location.line;
    }
    out << ',' << csvField(issue.detail) << '\n';
}

}  // namespace

std::string csvField(std::string_view text) {
    if (text.find_first_of(",\"\r\n") == std::string_view::npos) {
        return std::string(text);
    }
    std::string quoted = "\"";
    for (const char c : text) {
        if (c == '"') {
            quoted += '"';  // "" inside a quoted field means one "
        }
        quoted += c;
    }
    quoted += '"';
    return quoted;
}

void CsvIssueWriter::write(const QualityReport& report, std::ostream& out) const {
    out << "stream,type,sequence_from,sequence_to,timestamp,count,file,line,detail\n";
    for (const StreamReport& stream : report.streams) {
        for (const Issue& issue : stream.issues) {
            writeRow(issue, out);
        }
    }
    for (const Issue& issue : report.fileIssues) {
        writeRow(issue, out);
    }
}

}  // namespace sensorqc