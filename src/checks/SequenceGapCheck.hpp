#pragma once

#include "checks/IStreamCheck.hpp"

namespace sensorqc {

class SequenceGapCheck final : public IStreamCheck {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "sequence-gaps"; }

    void run(const Stream& stream, const StreamConfig& config,
             std::vector<Issue>& out) const override;
};

}  // namespace sensorqc