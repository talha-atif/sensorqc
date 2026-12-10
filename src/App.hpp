#pragma once

#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace sensorqc {

enum class ExitCode : int {
    Clean = 0,        // no irregularities found
    IssuesFound = 1,  // at least one irregularity or malformed row
    Error = 2,        // bad command line/config, or an input file could not be used
};

class App {
public:
    [[nodiscard]] ExitCode run(const std::vector<std::string>& args, std::ostream& out,
                               std::ostream& err) const;

    [[nodiscard]] static std::string_view version() noexcept;
};

}  // namespace sensorqc