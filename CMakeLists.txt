cmake_minimum_required(VERSION 3.16)
project(sensorqc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(sensorqc_core STATIC
    src/types.cpp)
target_include_directories(sensorqc_core PUBLIC src)
target_compile_options(sensorqc_core PUBLIC -Wall -Wextra -Wpedantic)


add_executable(sensorqc src/main.cpp)
target_link_libraries(sensorqc PRIVATE sensorqc_core)