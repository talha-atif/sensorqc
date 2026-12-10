#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "config/Config.hpp"
#include "analysis/QualityReport.hpp"
#include "domain/Stream.hpp"
#include "checks/IStreamCheck.hpp"

namespace sensorqc {

class QualityChecker {
public:
    explicit QualityChecker(std::vector<std::unique_ptr<IStreamCheck>> checks);

    [[nodiscard]] QualityReport analyze(const StreamSet& streams, const Config& config) const;

    [[nodiscard]] std::size_t checkCount() const noexcept { return checks_.size(); }

private:
    std::vector<std::unique_ptr<IStreamCheck>> checks_;
};

[[nodiscard]] std::vector<std::unique_ptr<IStreamCheck>> makeDefaultChecks();

}  // namespace sensorqc