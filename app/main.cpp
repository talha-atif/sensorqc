// sensorqc: Sensor Data Quality Checker
// All logic lives in App (testable); main only adapts argc/argv and the real streams.

#include <iostream>
#include <string>
#include <vector>

#include "App.hpp"
#include "common/Terminal.hpp"

int main(int argc, char* argv[])
{
    const std::vector<std::string> args(argv + 1, argv + argc);
    const bool styled = sensorqc::stdoutIsStyledTerminal();   // colours only in a real terminal
    return static_cast<int>(sensorqc::App{}.run(args, std::cout, std::cerr, styled));
}
