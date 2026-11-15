# CLI 集成测试：启动 urdf-cli，用 assets/samples 验证 --validate / --dump-tree 的端到端行为。
add_executable(urdf_cli_tests urdf_cli_test.cpp)
target_link_libraries(urdf_cli_tests PRIVATE GTest::gtest_main)
add_dependencies(urdf_cli_tests urdf-cli)

# 路径通过生成头文件注入，而不是 -D：
# compile_commands.json 里 -DNAME=\"...\" 的反斜杠转义会让 IDE 的 IntelliSense 解析失败。
file(GENERATE
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/urdf_cli_test_config.h"
  CONTENT "#pragma once
#define URDF_CLI_EXE_PATH \"$<TARGET_FILE:urdf-cli>\"
#define URDF_SAMPLES_DIR \"${CMAKE_SOURCE_DIR}/assets/samples\"
")
target_include_directories(urdf_cli_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

include(GoogleTest)
gtest_discover_tests(urdf_cli_tests)
