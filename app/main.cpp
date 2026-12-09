#include <cstdlib>
#include <iostream>

#ifndef SENSORQC_VERSION
#define SENSORQC_VERSION "unknown"  // fallback if built without CMake
#endif

int main() {
    std::cout << "sensorqc " << SENSORQC_VERSION << '\n'
              << "Usage: sensorqc [options] <file.csv> [more.csv ...]\n";
    return EXIT_SUCCESS;
}
