#pragma once

#include <iosfwd>

#include "analysis/QualityReport.hpp"

namespace sensorqc {

class IReportWriter {
public:
    virtual ~IReportWriter() = default;

    virtual void write(const QualityReport& report, std::ostream& out) const = 0;

protected:
    IReportWriter() = default;
    IReportWriter(const IReportWriter&) = default;
    IReportWriter& operator=(const IReportWriter&) = default;
    IReportWriter(IReportWriter&&) = default;
    IReportWriter& operator=(IReportWriter&&) = default;
};

}  // namespace sensorqc