add_executable(sensorqc_tests
    test_main.cpp
    test_harness.cpp
)
target_link_libraries(sensorqc_tests PRIVATE sensorqc_warnings)
add_test(NAME unit_tests COMMAND sensorqc_tests)