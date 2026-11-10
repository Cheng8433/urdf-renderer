#pragma once

// 项目级日志设施：控制台 + 滚动文件。放在 src/ 一级（而不是某个子模块里），
// 因为 core、渲染、工具层都要用；具体实现见 src/log/Log.cpp（urdf_log 库）。

// 转出 spdlog：各模块只 #include "Log.h" 即可直接写 spdlog::info/warn/error。
// 封装的是初始化与输出配置，日志 API 本身仍沿用 spdlog。
#include <spdlog/spdlog.h>

namespace urdf_renderer
{
    // 初始化全局日志：彩色控制台 + logs/urdf-renderer.log（5MB × 3 滚动）
    // 进程内只调一次；之后直接用 spdlog::info/warn/error，不必再传 logger。
    // 不调也能用 spdlog，只是没有彩色输出和落盘。
    void initLogging();
}
