cmake_minimum_required(VERSION 3.16)
project(sensorqc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Warning flags as an INTERFACE target so the library, app and tests all share them
add_library(sensorqc_warnings INTERFACE)
if(MSVC)
    target_compile_options(sensorqc_warnings INTERFACE /W4)
else()
    target_compile_options(sensorqc_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

add_library(sensorqc_core
    src/Record.cpp
    src/Issue.cpp
    src/Stream.cpp
    src/Config.cpp
    src/CsvLineSplitter.cpp
    src/CsvParser.cpp
    src/QualityReport.cpp
    src/QualityChecker.cpp
    src/ConfigFileParser.cpp
    src/CliParser.cpp
    src/checks/SortedView.cpp
    src/checks/SequenceGapCheck.cpp
    src/checks/DuplicateCheck.cpp
    src/checks/OutOfOrderCheck.cpp
    src/checks/TimingGapCheck.cpp
    src/output/TextReportWriter.cpp
)

target_include_directories(sensorqc_core PUBLIC src)
target_link_libraries(sensorqc_core PRIVATE sensorqc_warnings)

# Executable
add_executable(sensorqc app/main.cpp)
target_link_libraries(sensorqc PRIVATE sensorqc_core sensorqc_warnings)
target_compile_definitions(sensorqc PRIVATE SENSORQC_VERSION="${PROJECT_VERSION}")

enable_testing()
add_subdirectory(tests)