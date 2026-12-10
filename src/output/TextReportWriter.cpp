#include "output/TextReportWriter.hpp"

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <sstream>
#include <string_view>
#include <utility>

namespace sensorqc {

namespace {

constexpr std::size_t kLabelWidth = 31;  // longest label is 30 characters

void writeField(std::ostream& out, std::string_view label, const std::string& value) {
    out << "  " << label;
    if (label.size() < kLabelWidth) {
        out << std::string(kLabelWidth - label.size(), ' ');
    }
    out << ": " << value << '\n';
}

std::string plural(std::uint64_t count, std::string_view word) {
    std::string text = std::to_string(count) + " " + std::string(word);
    if (count != 1) {
        text += 's';
    }
    return text;
}

std::string formatNumber(double value) {
    std::ostringstream text;
    text << value;
    return text.str();
}

std::string describeLocation(const SourceLocation& location) {
    if (location.file.empty()) {
        return {};
    }
    return location.file + ":" + std::to_string(location.line);
}

}  // namespace

TextReportWriter::TextReportWriter(bool verbose, std::string timeUnit)
    : verbose_(verbose), timeUnit_(std::move(timeUnit)) {}

void TextReportWriter::write(const QualityReport& report, std::ostream& out) const {
    out << "Sensor data quality report\n"
        << "Records: " << report.totalRecords() << " in " << plural(report.streams.size(), "stream")
        << ", " << plural(report.fileIssues.size(), "malformed row") << '\n';

    std::size_t streamIssues = 0;
    for (const StreamReport& stream : report.streams) {
        writeStream(stream, out);
        streamIssues += stream.issues.size();
    }

    if (!report.fileIssues.empty()) {
        out << "\n--- Malformed rows (skipped) ---\n";
        for (const Issue& issue : report.fileIssues) {
            out << "  " << describeLocation(issue.location) << "  " << issue.detail << '\n';
        }
    }

    out << '\n';
    if (!report.hasIssues()) {
        out << "Overall: no irregularities found\n";
    } else {
        out << "Overall: " << plural(streamIssues, "issue") << " in streams, "
            << plural(report.fileIssues.size(), "malformed row") << '\n';
    }
}

void TextReportWriter::writeStream(const StreamReport& stream, std::ostream& out) const {
    out << "\n--- Stream " << stream.streamId << " ---\n";
    writeField(out, "Records processed", std::to_string(stream.recordCount));

    if (stream.timingChecked()) {
        const double threshold = stream.config.gapThreshold().value_or(0.0);
        writeField(out, "Expected interval",
                   std::to_string(*stream.config.expectedInterval) + " " + timeUnit_ +
                       " (gap if > " + formatNumber(threshold) + " " + timeUnit_ + ")");
    } else {
        writeField(out, "Expected interval", "not configured - timing checks skipped");
    }

    // Confirmed (sequence numbers) and inferred (timestamps only) are deliberately separate lines.
    const std::size_t missingRanges = stream.countOf(IssueType::MissingSequence);
    writeField(out, "Missing, CONFIRMED (sequence)",
               missingRanges == 0 ? "none"
                                  : plural(stream.sumOf(IssueType::MissingSequence), "record") +
                                        " in " + plural(missingRanges, "range"));

    if (stream.timingChecked()) {
        const std::size_t inferredGaps = stream.countOf(IssueType::InferredMissing);
        writeField(out, "Missing, INFERRED (timestamps)",
                   inferredGaps == 0
                       ? "none"
                       : "~" + plural(stream.sumOf(IssueType::InferredMissing), "record") + " in " +
                             plural(inferredGaps, "gap"));
        writeField(out, "Timing gaps (explained)",
                   std::to_string(stream.countOf(IssueType::TimingGap)));
        writeField(out, "Timestamp regressions",
                   std::to_string(stream.countOf(IssueType::TimestampRegression)));
    } else {
        writeField(out, "Missing, INFERRED (timestamps)", "n/a");
        writeField(out, "Timing gaps (explained)", "n/a");
        writeField(out, "Timestamp regressions", "n/a");
    }

    writeField(out, "Duplicates",
               std::to_string(stream.countOf(IssueType::DuplicateExact)) + " exact, " +
                   std::to_string(stream.countOf(IssueType::DuplicateConflict)) + " conflicting");
    writeField(out, "Out-of-order records", std::to_string(stream.countOf(IssueType::OutOfOrder)));
    writeField(out, "Result", stream.issues.empty() ? "OK" : plural(stream.issues.size(), "issue"));

    if (verbose_ && !stream.issues.empty()) {
        out << "  Details:\n";
        for (const Issue& issue : stream.issues) {
            out << "    - " << label(issue.type) << ": " << issue.detail;
            const std::string location = describeLocation(issue.location);
            if (!location.empty()) {
                out << " [" << location << "]";
            }
            out << '\n';
        }
    }
}

}  // namespace sensorqc