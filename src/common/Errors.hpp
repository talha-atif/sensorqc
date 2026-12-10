#pragma once

#include <stdexcept>

namespace sensorqc {

// Invalid command line or configuration file
class ConfigError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Input file cannot be opened, or unusable
class InputError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// An output file (e.g. --export) cannot be written
class OutputError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

}  // namespace sensorqc