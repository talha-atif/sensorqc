#pragma once

#include <string_view>
#include <vector>

#include "config/Config.hpp"
#include "domain/Issue.hpp"
#include "domain/Stream.hpp"

namespace sensorqc {

class IStreamCheck {
public:
    virtual ~IStreamCheck() = default;

    /// Short identifier
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    virtual void run(const Stream& stream, const StreamConfig& config,
                     std::vector<Issue>& out) const = 0;

protected:
    IStreamCheck() = default;
    IStreamCheck(const IStreamCheck&) = default;
    IStreamCheck& operator=(const IStreamCheck&) = default;
    IStreamCheck(IStreamCheck&&) = default;
    IStreamCheck& operator=(IStreamCheck&&) = default;
};

}  // namespace sensorqc