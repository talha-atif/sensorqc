#include <iostream>
#include <string>
#include <vector>

#include "App.hpp"

int main(int argc, char* argv[]) {
    const std::vector<std::string> args(argv + 1, argv + argc);
    return static_cast<int>(sensorqc::App{}.run(args, std::cout, std::cerr));
}