add_executable(unit_tests smoke.cpp log_test.cpp tools_test.cpp robot_model_test.cpp main.cpp)
target_link_libraries(unit_tests PRIVATE GTest::gtest urdf_core)

include(GoogleTest)
gtest_discover_tests(unit_tests)
