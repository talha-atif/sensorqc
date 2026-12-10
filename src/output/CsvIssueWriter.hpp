#pragma once

#include <string>
#include <string_view>

#include "output/IReportWriter.hpp"

namespace sensorqc {

class CsvIssueWriter final : public IReportWriter {
public:
    void write(const QualityReport& report, std::ostream& out) const override;
};

[[nodiscard]] std::string csvField(std::string_view text);

}  // namespace sensorqc