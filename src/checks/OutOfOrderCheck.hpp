#pragma once

#include "checks/IStreamCheck.hpp"

namespace sensorqc {

class OutOfOrderCheck final : public IStreamCheck {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "out-of-order"; }

    void run(const Stream& stream, const StreamConfig& config,
             std::vector<Issue>& out) const override;
};

}  // namespace sensorqc