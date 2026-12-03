# 无界面入口：只依赖 core/log，CI 与无 GPU 环境可直接运行。
add_executable(urdfc main.cpp cli.h cli.cpp)
target_link_libraries(urdfc PRIVATE urdf_core urdf_log)

# 版本与构建日期：唯一来源是根 CMakeLists 的 project(VERSION)。
string(TIMESTAMP URDF_RENDERER_BUILD_DATE "%Y-%m-%d")
target_compile_definitions(urdfc PRIVATE
  URDF_RENDERER_VERSION="${PROJECT_VERSION}"
  URDF_RENDERER_BUILD_DATE="${URDF_RENDERER_BUILD_DATE}")
