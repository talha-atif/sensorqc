#pragma once

#include <string>

#include "output/IReportWriter.hpp"

namespace sensorqc {

class TextReportWriter final : public IReportWriter {
public:
    TextReportWriter(bool verbose, std::string timeUnit);

    void write(const QualityReport& report, std::ostream& out) const override;

private:
    void writeStream(const StreamReport& stream, std::ostream& out) const;

    bool verbose_;
    std::string timeUnit_;
};

}  // namespace sensorqc