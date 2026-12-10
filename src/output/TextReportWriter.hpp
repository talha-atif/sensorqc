#pragma once

#include <string>

#include "output/IReportWriter.hpp"

namespace sensorqc {

/// How the text report looks.
struct TextReportOptions {
    bool verbose = false;          ///< also list every single finding under each stream
    std::string timeUnit = "ms";   ///< printed after intervals
    std::string title;             ///< e.g. "sensorqc 0.1.0", shown in the banner if not empty
    bool styled = false;           ///< ANSI colours + Unicode symbols; only for a real terminal
};

/// Human-readable report (FR-OUT-01..03): a banner, a summary table with one row per
/// stream, one section per stream grouped into "missing data", "timing" and
/// "integrity", and a one-line result at the end.
/// Confirmed and inferred missing data are always shown separately (FR-OUT-02).
/// Plain mode (default) uses only ASCII and no colour codes, so output that is
/// piped into a file or another program stays clean.
class TextReportWriter final : public IReportWriter {
public:
    explicit TextReportWriter(TextReportOptions options);

    void write(const QualityReport& report, std::ostream& out) const override;

private:
    TextReportOptions options_;
};

} // namespace sensorqc
