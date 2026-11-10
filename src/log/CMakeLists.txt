# 全项目通用日志设施，core / 渲染 / 工具层都能直接 include "Log.h"
add_library(urdf_log STATIC Log.cpp)
target_include_directories(urdf_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(urdf_log PUBLIC spdlog::spdlog)