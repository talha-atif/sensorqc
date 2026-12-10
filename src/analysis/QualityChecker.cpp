#include "analysis/QualityChecker.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "checks/DuplicateCheck.hpp"
#include "checks/OutOfOrderCheck.hpp"
#include "checks/SequenceGapCheck.hpp"
#include "checks/TimingGapCheck.hpp"

namespace sensorqc {

namespace {

std::string toLower(std::string_view text) {
    std::string lower;
    for (const char c : text) {
        lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lower;
}

std::string unknownStreamWarning(const std::string& id, const StreamSet& streams) {
    constexpr std::size_t kMaxListed = 10;  // keeps the line readable with thousands of streams
    std::string known;
    std::size_t listed = 0;
    std::string suggestion;
    for (const auto& [name, stream] : streams) {
        if (listed < kMaxListed) {
            known += (known.empty() ? "" : ", ") + name;
            ++listed;
        }
        if (suggestion.empty() && toLower(name) == toLower(id)) {
            suggestion = name;
        }
    }
    if (streams.size() > listed) {
        known += " and " + std::to_string(streams.size() - listed) + " more";
    }

    std::string warning =
        "settings for stream '" + id + "' are not used: the data has no such stream";
    if (!suggestion.empty()) {
        warning += " (did you mean '" + suggestion + "'?)";
    } else if (!known.empty()) {
        warning += " (streams: " + known + ")";
    }
    return warning;
}

}  // namespace

QualityChecker::QualityChecker(std::vector<std::unique_ptr<IStreamCheck>> checks)
    : checks_(std::move(checks)) {
    for (const auto& check : checks_) {
        if (!check) {
            throw std::invalid_argument("QualityChecker: a check must not be null");
        }
    }
}

QualityReport QualityChecker::analyze(const StreamSet& streams, const Config& config) const {
    QualityReport report;
    report.streams.reserve(streams.size());

    for (const auto& [id, stream] : streams) {
        StreamReport streamReport;
        streamReport.streamId = id;
        streamReport.recordCount = stream.size();
        streamReport.config = config.forStream(id);

        for (const auto& check : checks_) {
            check->run(stream, streamReport.config, streamReport.issues);
        }

        std::stable_sort(streamReport.issues.begin(), streamReport.issues.end(),
                         [](const Issue& a, const Issue& b) {
                             return std::tie(a.sequenceFrom, a.type) <
                                    std::tie(b.sequenceFrom, b.type);
                         });

        report.streams.push_back(std::move(streamReport));
    }

    // A typo or wrong case in a stream name would otherwise silently disable its timing checks
    for (const auto& [id, settings] : config.streams) {
        if (streams.find(id) == nullptr) {
            report.warnings.push_back(unknownStreamWarning(id, streams));
        }
    }
    return report;
}

std::vector<std::unique_ptr<IStreamCheck>> makeDefaultChecks() {
    std::vector<std::unique_ptr<IStreamCheck>> checks;
    checks.push_back(std::make_unique<SequenceGapCheck>());
    checks.push_back(std::make_unique<DuplicateCheck>());
    checks.push_back(std::make_unique<OutOfOrderCheck>());
    checks.push_back(std::make_unique<TimingGapCheck>());
    return checks;
}

}  // namespace sensorqc