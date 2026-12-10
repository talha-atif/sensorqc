#include "config/CliParser.hpp"

#include <cctype>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "common/Errors.hpp"

namespace sensorqc {

namespace {

const std::string& requireValue(const std::vector<std::string>& args, std::size_t& i) {
    if (i + 1 >= args.size()) {
        throw ConfigError("option " + args[i] + " needs a value");
    }
    // "--export -v" would otherwise write a file named "-v"; negative numbers stay allowed
    const std::string& value = args[i + 1];
    if (value.size() > 1 && value[0] == '-' &&
        !std::isdigit(static_cast<unsigned char>(value[1]))) {
        throw ConfigError("option " + args[i] + " needs a value, but got the option '" + value +
                          "'");
    }
    return args[++i];
}

std::pair<std::string, std::string> splitAssignment(const std::string& option,
                                                    const std::string& text) {
    const auto equals = text.find('=');
    if (equals == std::string::npos || equals == 0) {
        throw ConfigError("option " + option + " expects NAME=VALUE, got '" + text + "'");
    }
    return {text.substr(0, equals), text.substr(equals + 1)};
}

}  // namespace

std::string_view CliParser::usage() noexcept {
    return "Usage: sensorqc [options] <file.csv> [more.csv ...]\n"
           "\n"
           "Options:\n"
           "  --interval STREAM=N   expected sampling interval of a stream (repeatable)\n"
           "  --gap-factor F        a gap is a time step > F x interval (default 1.5)\n"
           "  --config FILE         read settings from a key=value file\n"
           "  --set KEY=VALUE       any config-file setting, e.g. --set column.sequence=seq\n"
           "  --export FILE         also write all irregularities to a CSV file\n"
           "  --verbose, -v         list every finding, not only the counts\n"
           "  --no-color            plain text output, even in a terminal\n"
           "  --help, -h            show this help\n"
           "\n"
           "Exit codes: 0 = no irregularities, 1 = irregularities found, 2 = error\n";
}

CommandLine CliParser::parse(const std::vector<std::string>& args) const {
    CommandLine result;
    Config& config = result.config;

    // --help must work even if the rest of the command line or the config file is broken
    for (const std::string& arg : args) {
        if (arg == "--help" || arg == "-h") {
            result.helpRequested = true;
            return result;
        }
    }

    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--config") {
            const std::string& path = requireValue(args, i);
            fileParser_.parseFileInto(path, config);
            config.configFiles.push_back(path);
        }
    }

    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];

        if (arg == "--config") {
            ++i;  // already handled in pass 1
        } else if (arg == "--interval") {
            const auto [stream, value] = splitAssignment(arg, requireValue(args, i));
            applyConfigSetting(config, "interval." + stream, value);
        } else if (arg == "--gap-factor") {
            applyConfigSetting(config, "gap_factor", requireValue(args, i));
        } else if (arg == "--set") {
            const auto [key, value] = splitAssignment(arg, requireValue(args, i));
            applyConfigSetting(config, key, value);
        } else if (arg == "--export") {
            config.exportPath = requireValue(args, i);
        } else if (arg == "--verbose" || arg == "-v") {
            config.verbose = true;
        } else if (arg == "--no-color") {
            config.color = false;
        } else if (!arg.empty() && arg.front() == '-') {
            throw ConfigError("unknown option '" + arg + "'");
        } else {
            config.inputFiles.push_back(arg);
        }
    }

    if (config.inputFiles.empty()) {
        throw ConfigError("no input files given");
    }
    config.validate();
    return result;
}

}  // namespace sensorqc