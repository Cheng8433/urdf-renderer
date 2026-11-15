#include "log.h"
#include "app.h"
#include <exception>
#include <iostream>
// 由 src/app/CMakeLists.txt 注入；直接用编译器/IDE 编译时保留兜底值。
#ifndef URDF_RENDERER_VERSION
#define URDF_RENDERER_VERSION "unknown"
#endif
#ifndef URDF_RENDERER_BUILD_DATE
#define URDF_RENDERER_BUILD_DATE "unknown"
#endif

namespace
{
    void LogVersionMessage()
    {
        spdlog::info("urdfr version: {} build_date: {}", URDF_RENDERER_VERSION,
                     URDF_RENDERER_BUILD_DATE);
    }
}
int main()
{
    urdf_renderer::initLogging();
    LogVersionMessage();
    // 统一收尾：确保日志落盘、控制台代码页还原后再退出。

    int ExitCode = 0;
    try
    {
        urdf_renderer::app::App app;
        ExitCode = app.run();
    }
    catch (const std::exception& e)
    {
        ExitCode = 1;
        spdlog::error("urdfr 运行错误,错误信息:{}", e.what());
        std::cerr << "urdfr 运行错误: " << e.what() << "\n";
    }
    spdlog::default_logger()->flush();
    return ExitCode;
}