add_executable(unit_tests
  log_test.cpp
  robot_model_test.cpp
  kinematics_test.cpp
  image_loader_test.cpp
  main.cpp)
target_link_libraries(unit_tests PRIVATE GTest::gtest urdf_core urdf_log urdf_io)

# 资源路径通过生成头文件注入，而不是 -D（理由见 test/integration/CMakeLists.txt）。
file(GENERATE
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/urdf_unit_test_config.h"
  CONTENT "#pragma once
#define URDF_ASSETS_DIR \"${CMAKE_SOURCE_DIR}/assets\"
")
target_include_directories(unit_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

include(GoogleTest)
gtest_discover_tests(unit_tests)
