add_executable(urdfr main.cpp app.h app.cpp debug_model.h debug_model.cpp)

target_include_directories(urdfr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(urdfr PRIVATE urdf_core urdf_render urdf_ui urdf_log urdf_scene)

# 版本与构建日期：唯一来源是根 CMakeLists 的 project(VERSION)。
string(TIMESTAMP URDF_RENDERER_BUILD_DATE "%Y-%m-%d")
target_compile_definitions(urdfr PRIVATE
  URDF_RENDERER_VERSION="${PROJECT_VERSION}"
  URDF_RENDERER_BUILD_DATE="${URDF_RENDERER_BUILD_DATE}")
