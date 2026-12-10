add_executable(sensorqc_tests
    test_app.cpp
    test_main.cpp
    test_harness.cpp
    test_record.cpp
    test_issue.cpp
    test_stream.cpp
    test_config.cpp
    test_csv_line_splitter.cpp
    test_csv_parser.cpp
    test_sequence_gap_checker.cpp
    test_duplicate_check.cpp
    test_out_of_order_check.cpp
    test_timing_gap_check.cpp
    test_quality_checker.cpp
    test_text_report_writer.cpp
    test_config_file_parser.cpp
    test_cli_parser.cpp
    test_datasets.cpp
    test_csv_issue_writer.cpp
)

target_link_libraries(sensorqc_tests PRIVATE sensorqc_core sensorqc_warnings)

target_compile_definitions(sensorqc_tests PRIVATE SENSORQC_DATA_DIR="${PROJECT_SOURCE_DIR}/data")
add_test(NAME unit_tests COMMAND sensorqc_tests)