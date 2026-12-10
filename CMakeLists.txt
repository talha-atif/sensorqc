cmake_minimum_required(VERSION 3.16)
project(sensorqc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(sensorqc_warnings INTERFACE)
if(MSVC)
    target_compile_options(sensorqc_warnings INTERFACE /W4)
else()
    target_compile_options(sensorqc_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

add_library(sensorqc_core
    src/App.cpp
    src/common/Terminal.cpp
    src/domain/Record.cpp
    src/domain/Issue.cpp
    src/domain/Stream.cpp
    src/config/Config.cpp
    src/input/CsvLineSplitter.cpp
    src/input/CsvParser.cpp
    src/analysis/QualityReport.cpp
    src/analysis/QualityChecker.cpp
    src/config/ConfigFileParser.cpp
    src/config/CliParser.cpp
    src/checks/SortedView.cpp
    src/checks/SequenceGapCheck.cpp
    src/checks/DuplicateCheck.cpp
    src/checks/OutOfOrderCheck.cpp
    src/checks/TimingGapCheck.cpp
    src/output/TextReportWriter.cpp
    src/output/CsvIssueWriter.cpp
)

target_include_directories(sensorqc_core PUBLIC src)
target_link_libraries(sensorqc_core PRIVATE sensorqc_warnings)
target_compile_definitions(sensorqc_core PRIVATE SENSORQC_VERSION="${PROJECT_VERSION}")

add_executable(sensorqc app/main.cpp)
target_link_libraries(sensorqc PRIVATE sensorqc_core sensorqc_warnings)

enable_testing()
add_subdirectory(tests)