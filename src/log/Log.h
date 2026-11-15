#pragma once

// 项目级日志设施：滚动文件日志。放在 src/ 一级（而不是某个子模块里），
// 因为 core、渲染、工具层都要用；具体实现见 src/log/Log.cpp（urdf_log 库）。
// 控制台输出由调用方用 std::cout 负责，日志只负责落盘归档。

// 转出 spdlog：各模块只 #include "Log.h" 即可直接写 spdlog::info/warn/error。
// 封装的是初始化与输出配置，日志 API 本身仍沿用 spdlog。
#include <spdlog/spdlog.h>

namespace urdf_renderer
{
    // 初始化全局日志：写入 logs/urdf-renderer.log（5MB × 3 滚动）
    // 进程内只调一次；之后直接用 spdlog::info/warn/error，不必再传 logger。
    // 不调也能用 spdlog，只是不会落盘。
    void initLogging();

    // Windows 控制台默认代码页是 936（GBK），而 std::cout 写出的是 UTF-8 字节，
    // 不切换会乱码。进入 main 时切到 UTF-8，退出时用返回值恢复：
    //     const unsigned int previous_cp = enableUtf8Console();
    //     ...
    //     restoreConsoleCodePage(previous_cp);
    // 非 Windows 平台为空操作。
    unsigned int enableUtf8Console();
    void restoreConsoleCodePage(unsigned int previous);
}
