#pragma once

#include <iosfwd>
#include <string>
#include <string_view>

#include "config/Config.hpp"

namespace sensorqc {

// Throws ConfigError for an unknown key or an invalid value.
void applyConfigSetting(Config& config, std::string_view key, std::string_view value);

// Reads "key = value" lines. Blank lines and lines starting with '#' are ignored.
class ConfigFileParser {
public:
    void parseInto(std::istream& in, const std::string& sourceName, Config& config) const;

    void parseFileInto(const std::string& path, Config& config) const;
};

}  // namespace sensorqc