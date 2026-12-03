# 全项目通用日志设施，core / 渲染 / 工具层都能直接 include "Log.h"
add_library(urdf_log STATIC Log.cpp DiagnosticLog.cpp DiagnosticLog.h)
target_include_directories(urdf_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# DiagnosticLog 的公共头文件暴露 core::Diagnostic，因此 urdf_core 需随接口传递。
target_link_libraries(urdf_log PUBLIC spdlog::spdlog urdf_core)