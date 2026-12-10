#include "output/TextReportWriter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace sensorqc {

namespace {

constexpr std::size_t kWidth = 78;  // total line width of rules and the banner

/// The meaning of a line, which decides its colour and symbol.
enum class Tone { Plain, Good, Info, Warn, Bad, Muted, Heading };

/// Every visual decision in one place: colours and Unicode symbols when styled,
/// plain ASCII otherwise. The rest of the writer only says WHAT a line means.
class Style {
public:
    explicit Style(bool styled) noexcept : styled_(styled) {}

    [[nodiscard]] std::string paint(std::string_view text, Tone tone) const {
        const std::string_view code = colourCode(tone);
        if (!styled_ || code.empty()) {
            return std::string(text);
        }
        return std::string(code) + std::string(text) + "\033[0m";
    }

    /// Status symbol in front of a line, coloured. Same width for every tone.
    [[nodiscard]] std::string mark(Tone tone) const {
        if (styled_) {
            switch (tone) {
                case Tone::Good: return paint("✔", tone);
                case Tone::Bad: return paint("✘", tone);
                case Tone::Warn: return paint("▲", tone);
                case Tone::Info: return paint("•", tone);
                default: return paint("–", Tone::Muted);
            }
        }
        switch (tone) {
            case Tone::Good: return "[+]";
            case Tone::Bad: return "[x]";
            case Tone::Warn: return "[~]";
            case Tone::Info: return "[i]";
            default: return "[-]";
        }
    }
    [[nodiscard]] std::size_t markWidth() const noexcept { return styled_ ? 1 : 3; }

    [[nodiscard]] std::string rule(std::size_t width, std::string_view fancy, char plain) const {
        std::string line;
        for (std::size_t i = 0; i < width; ++i) {
            line += styled_ ? std::string(fancy) : std::string(1, plain);
        }
        return line;
    }

    [[nodiscard]] std::string_view dot() const noexcept { return styled_ ? " · " : " | "; }
    [[nodiscard]] std::string_view arrow() const noexcept { return styled_ ? "▸" : ">"; }
    [[nodiscard]] bool styled() const noexcept { return styled_; }

private:
    [[nodiscard]] static std::string_view colourCode(Tone tone) noexcept {
        switch (tone) {
            case Tone::Good: return "\033[32m";    // green
            case Tone::Info: return "\033[36m";    // cyan
            case Tone::Warn: return "\033[33m";    // yellow
            case Tone::Bad: return "\033[1;31m";   // bold red
            case Tone::Muted: return "\033[2m";    // dim
            case Tone::Heading: return "\033[1m";  // bold
            case Tone::Plain: return "";
        }
        return "";
    }

    bool styled_;
};

// ------------------------------------------------------------------ helpers

std::string plural(std::uint64_t count, std::string_view word) {
    std::string text = std::to_string(count) + " " + std::string(word);
    if (count != 1) {
        text += 's';
    }
    return text;
}

std::string padRight(std::string text, std::size_t width) {
    if (text.size() < width) {
        text.append(width - text.size(), ' ');
    }
    return text;
}

std::string padLeft(const std::string& text, std::size_t width) {
    return text.size() < width ? std::string(width - text.size(), ' ') + text : text;
}

/// Shortest natural form: 15 -> "15", 12.5 -> "12.5"
std::string formatNumber(double value) {
    std::ostringstream text;
    text << value;
    return text.str();
}

// Text from the input files (stream ids, file names, details) is printed as-is otherwise, so a
// control character such as ESC could clear the screen or fake output in a terminal.
std::string printable(std::string_view text) {
    constexpr char kHex[] = "0123456789abcdef";
    std::string result;
    result.reserve(text.size());
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x20 || byte == 0x7F) {
            result += "\\x";
            result += kHex[byte >> 4];
            result += kHex[byte & 0x0F];
        } else {
            result += c;
        }
    }
    return result;
}

std::string describeLocation(const SourceLocation& location) {
    if (location.file.empty()) {
        return {};
    }
    return printable(location.file) + ":" + std::to_string(location.line);
}

std::string describeSequences(const Issue& issue) {
    if (issue.sequenceFrom == issue.sequenceTo) {
        return "seq " + std::to_string(issue.sequenceFrom);
    }
    return "seq " + std::to_string(issue.sequenceFrom) + "-" + std::to_string(issue.sequenceTo);
}

/// How serious a finding is, for its colour and symbol.
Tone toneOf(IssueType type) noexcept {
    switch (type) {
        case IssueType::MissingSequence:
        case IssueType::DuplicateConflict:
        case IssueType::TimestampRegression:
        case IssueType::MalformedRow: return Tone::Bad;  // data is lost or wrong
        case IssueType::InferredMissing:
        case IssueType::DuplicateExact:
        case IssueType::OutOfOrder: return Tone::Warn;  // suspicious or estimated
        case IssueType::TimingGap: return Tone::Info;   // explained by another finding
    }
    return Tone::Plain;
}

std::string streamStatus(const StreamReport& stream) {
    return stream.issues.empty() ? "OK" : plural(stream.issues.size(), "issue");
}

// ----------------------------------------------------------------- sections

class ReportPrinter {
public:
    ReportPrinter(const TextReportOptions& options, std::ostream& out)
        : options_(options), style_(options.styled), out_(out) {}

    void print(const QualityReport& report) {
        printBanner(report);
        printWarnings(report);
        printSummary(report);
        for (const StreamReport& stream : report.streams) {
            printStream(stream);
        }
        printMalformedRows(report);
        printResult(report);
    }

private:
    void printBanner(const QualityReport& report) {
        const std::string left = "SENSOR DATA QUALITY REPORT";
        const std::string& right = options_.title;
        const std::size_t inner = kWidth - 2;
        const std::size_t gap =
            inner > left.size() + right.size() + 2 ? inner - left.size() - right.size() - 2 : 1;

        const std::string side = style_.styled() ? "│" : "|";
        out_ << (style_.styled() ? "╭" : "+") << style_.rule(inner, "─", '-')
             << (style_.styled() ? "╮" : "+") << '\n'
             << side << ' ' << style_.paint(left, Tone::Heading) << std::string(gap, ' ')
             << style_.paint(right, Tone::Muted) << ' ' << side << '\n'
             << (style_.styled() ? "╰" : "+") << style_.rule(inner, "─", '-')
             << (style_.styled() ? "╯" : "+") << '\n';

        if (!report.inputFiles.empty()) {
            std::string files;
            for (const std::string& file : report.inputFiles) {
                files += (files.empty() ? "" : ", ") + printable(file);
            }
            out_ << "  " << style_.paint("Input  ", Tone::Muted) << "  " << files << '\n';
        }
        out_ << "  " << style_.paint("Records", Tone::Muted) << "  " << report.totalRecords()
             << " in " << plural(report.streams.size(), "stream") << style_.dot()
             << plural(report.fileIssues.size(), "malformed row") << "\n\n";
    }

    void printWarnings(const QualityReport& report) {
        if (report.warnings.empty()) {
            return;
        }
        out_ << "  " << style_.paint("WARNINGS", Tone::Heading) << '\n';
        for (const std::string& warning : report.warnings) {
            out_ << "    " << style_.mark(Tone::Warn) << ' '
                 << style_.paint(printable(warning), Tone::Warn) << '\n';
        }
        out_ << '\n';
    }

    void printSummary(const QualityReport& report) {
        if (report.streams.empty()) {
            return;
        }

        // Column widths follow the content, so long stream ids or huge counts stay aligned
        constexpr std::size_t kColumns = 7;
        using Row = std::array<std::string, kColumns>;
        const Row header{"Stream",   "Records",    "Interval", "Missing",
                         "Inferred", "Duplicates", "Late"};
        std::vector<Row> rows;
        for (const StreamReport& stream : report.streams) {
            const bool timed = stream.timingChecked();
            const std::uint64_t inferred = stream.sumOf(IssueType::InferredMissing);
            const std::size_t duplicates = stream.countOf(IssueType::DuplicateExact) +
                                           stream.countOf(IssueType::DuplicateConflict);
            rows.push_back(Row{
                printable(stream.streamId), std::to_string(stream.recordCount),
                timed ? std::to_string(*stream.config.expectedInterval) + " " + options_.timeUnit
                      : "n/a",
                std::to_string(stream.sumOf(IssueType::MissingSequence)),
                !timed ? "n/a" : (inferred == 0 ? "0" : "~" + std::to_string(inferred)),
                std::to_string(duplicates), std::to_string(stream.countOf(IssueType::OutOfOrder))});
        }

        std::array<std::size_t, kColumns> widths{};
        for (std::size_t c = 0; c < kColumns; ++c) {
            widths[c] = header[c].size();
            for (const Row& row : rows) {
                widths[c] = std::max(widths[c], row[c].size());
            }
        }
        const auto formatRow = [&widths](const Row& row) {
            std::string line = padRight(row[0], widths[0]);  // stream id: left-aligned
            for (std::size_t c = 1; c < kColumns; ++c) {
                line += "  " + padLeft(row[c], widths[c]);
            }
            return line + "  ";
        };

        const std::string headerLine = formatRow(header) + "Status";
        out_ << "  " << style_.paint("SUMMARY", Tone::Heading) << '\n'
             << "  " << style_.paint(headerLine, Tone::Muted) << '\n'
             << "  " << style_.paint(style_.rule(headerLine.size(), "─", '-'), Tone::Muted) << '\n';

        for (std::size_t r = 0; r < rows.size(); ++r) {
            const StreamReport& stream = report.streams[r];
            const Tone tone = stream.issues.empty() ? Tone::Good : Tone::Bad;
            out_ << "  " << formatRow(rows[r]) << style_.mark(tone) << ' '
                 << style_.paint(streamStatus(stream), tone) << '\n';
        }
        out_ << "  "
             << style_.paint("Missing  = confirmed by sequence numbers   Late = out of order",
                             Tone::Muted)
             << "\n  " << style_.paint("Inferred = estimated from timestamps only", Tone::Muted)
             << "\n\n";
    }

    void printStream(const StreamReport& stream) {
        // Header rule with the stream name on the left and its status on the right
        const Tone statusTone = stream.issues.empty() ? Tone::Good : Tone::Bad;
        const std::string status = streamStatus(stream);
        const std::string id = printable(stream.streamId);
        const std::size_t used = 3 + id.size() + 1 + 1 + style_.markWidth() + 1 + status.size();
        const std::size_t fill = kWidth > used ? kWidth - used : 2;
        out_ << style_.paint(style_.rule(2, "━", '='), Tone::Muted) << ' '
             << style_.paint(id, Tone::Heading) << ' '
             << style_.paint(style_.rule(fill, "━", '='), Tone::Muted) << ' '
             << style_.mark(statusTone) << ' ' << style_.paint(status, statusTone) << '\n';

        std::string facts = plural(stream.recordCount, "record");
        if (stream.timingChecked()) {
            const double threshold = stream.config.gapThreshold().value_or(0.0);
            facts += std::string(style_.dot()) + "expected every " +
                     std::to_string(*stream.config.expectedInterval) + " " + options_.timeUnit +
                     std::string(style_.dot()) + "gap if > " + formatNumber(threshold) + " " +
                     options_.timeUnit;
        } else {
            facts += std::string(style_.dot()) + "no interval configured, timing checks skipped";
        }
        out_ << "  " << style_.paint(facts, Tone::Muted) << "\n\n";

        // --- Missing data: confirmed and inferred are deliberately separate lines
        group("Missing data");
        const std::size_t ranges = stream.countOf(IssueType::MissingSequence);
        line(ranges == 0 ? Tone::Good : Tone::Bad, "Confirmed by sequence",
             ranges == 0 ? "none"
                         : plural(stream.sumOf(IssueType::MissingSequence), "record") + " in " +
                               plural(ranges, "range"));
        if (stream.timingChecked()) {
            const std::size_t gaps = stream.countOf(IssueType::InferredMissing);
            line(gaps == 0 ? Tone::Good : Tone::Warn, "Inferred from timestamps",
                 gaps == 0 ? "none"
                           : "~" + plural(stream.sumOf(IssueType::InferredMissing), "record") +
                                 " in " + plural(gaps, "gap") + " (estimate)");
        } else {
            line(Tone::Muted, "Inferred from timestamps", "skipped (no interval)");
        }

        // --- Timing
        group("Timing");
        if (stream.timingChecked()) {
            const std::size_t explained = stream.countOf(IssueType::TimingGap);
            line(explained == 0 ? Tone::Good : Tone::Info, "Gaps explained by missing",
                 explained == 0 ? "none" : std::to_string(explained));
            const std::size_t regressions = stream.countOf(IssueType::TimestampRegression);
            line(regressions == 0 ? Tone::Good : Tone::Bad, "Timestamp regressions",
                 regressions == 0 ? "none" : std::to_string(regressions));
        } else {
            line(Tone::Muted, "Timing checks", "skipped (no interval)");
        }

        // --- Integrity
        group("Integrity");
        const std::size_t exact = stream.countOf(IssueType::DuplicateExact);
        const std::size_t conflicting = stream.countOf(IssueType::DuplicateConflict);
        line(conflicting > 0 ? Tone::Bad : (exact > 0 ? Tone::Warn : Tone::Good), "Duplicates",
             exact + conflicting == 0 ? "none"
                                      : std::to_string(exact) + " exact, " +
                                            std::to_string(conflicting) + " conflicting");
        const std::size_t late = stream.countOf(IssueType::OutOfOrder);
        line(late == 0 ? Tone::Good : Tone::Warn, "Out-of-order records",
             late == 0 ? "none" : std::to_string(late));

        if (options_.verbose && !stream.issues.empty()) {
            group("Findings");
            for (const Issue& issue : stream.issues) {
                const Tone tone = toneOf(issue.type);
                out_ << "    " << style_.paint(style_.arrow(), tone) << ' '
                     << style_.paint(label(issue.type), tone) << style_.dot()
                     << describeSequences(issue);
                const std::string location = describeLocation(issue.location);
                if (!location.empty()) {
                    out_ << style_.dot() << style_.paint(location, Tone::Muted);
                }
                out_ << "\n      " << printable(issue.detail) << '\n';
            }
        }
        out_ << '\n';
    }

    void printMalformedRows(const QualityReport& report) {
        if (report.fileIssues.empty()) {
            return;
        }
        // The first rows are always shown (they tell the user what to fix); a broken file with
        // a million bad rows must not turn the report into a million lines without --verbose
        constexpr std::size_t kMaxListed = 20;
        const std::size_t total = report.fileIssues.size();
        const std::size_t shown = options_.verbose ? total : std::min(total, kMaxListed);

        out_ << "  " << style_.paint("MALFORMED ROWS (skipped)", Tone::Heading) << '\n';
        for (std::size_t i = 0; i < shown; ++i) {
            const Issue& issue = report.fileIssues[i];
            out_ << "    " << style_.mark(Tone::Bad) << ' '
                 << style_.paint(describeLocation(issue.location), Tone::Muted) << "  "
                 << printable(issue.detail) << '\n';
        }
        if (shown < total) {
            out_ << "    "
                 << style_.paint("... and " + std::to_string(total - shown) +
                                     " more (use --verbose or --export to see all)",
                                 Tone::Muted)
                 << '\n';
        }
        out_ << '\n';
    }

    void printResult(const QualityReport& report) {
        out_ << style_.paint(style_.rule(kWidth, "═", '='), Tone::Muted) << '\n';

        if (!report.hasIssues()) {
            out_ << style_.mark(Tone::Good) << ' '
                 << style_.paint("RESULT: no irregularities found", Tone::Good) << style_.dot()
                 << plural(report.totalRecords(), "record") << " in "
                 << plural(report.streams.size(), "stream") << '\n';
            return;
        }

        std::size_t issues = 0;
        std::size_t affected = 0;
        for (const StreamReport& stream : report.streams) {
            issues += stream.issues.size();
            affected += stream.issues.empty() ? 0 : 1;
        }

        std::string result = "RESULT: ";
        if (issues > 0) {
            result += plural(issues, "issue") + " in " + std::to_string(affected) + " of " +
                      plural(report.streams.size(), "stream");
        }
        if (!report.fileIssues.empty()) {
            result +=
                (issues > 0 ? " and " : "") + plural(report.fileIssues.size(), "malformed row");
        }
        out_ << style_.mark(Tone::Bad) << ' ' << style_.paint(result, Tone::Bad) << '\n';
        if (issues > 0 && !options_.verbose) {
            out_ << style_.paint("  Run with --verbose to list every finding with its CSV line.",
                                 Tone::Muted)
                 << '\n';
        }
    }

    void group(std::string_view title) {
        out_ << "  " << style_.paint(title, Tone::Heading) << '\n';
    }

    void line(Tone tone, std::string_view name, const std::string& value) {
        out_ << "    " << style_.mark(tone) << "  " << padRight(std::string(name), 27)
             << style_.paint(value, tone == Tone::Good ? Tone::Plain : tone) << '\n';
    }

    const TextReportOptions& options_;
    Style style_;
    std::ostream& out_;
};

}  // namespace

TextReportWriter::TextReportWriter(TextReportOptions options) : options_(std::move(options)) {}

void TextReportWriter::write(const QualityReport& report, std::ostream& out) const {
    ReportPrinter(options_, out).print(report);
}

}  // namespace sensorqc
