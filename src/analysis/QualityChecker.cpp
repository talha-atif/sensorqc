#include "analysis/QualityChecker.hpp"

#include <algorithm>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "checks/DuplicateCheck.hpp"
#include "checks/OutOfOrderCheck.hpp"
#include "checks/SequenceGapCheck.hpp"
#include "checks/TimingGapCheck.hpp"

namespace sensorqc {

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