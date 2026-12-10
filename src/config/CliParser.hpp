#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "config/Config.hpp"
#include "config/ConfigFileParser.hpp"

namespace sensorqc {

struct CommandLine {
    Config config;
    bool helpRequested = false;
};

class CliParser {
public:
    [[nodiscard]] CommandLine parse(const std::vector<std::string>& args) const;

    [[nodiscard]] static std::string_view usage() noexcept;

private:
    ConfigFileParser fileParser_;
};

}  // namespace sensorqc