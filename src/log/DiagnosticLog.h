#pragma once

#include "diagnostic/Diagnostic.h"

#include <vector>

namespace urdf_renderer
{
    // 把解析/校验诊断按严重级别写入 spdlog（落盘文件），CLI 与 GUI 共用。
    // 控制台/面板的展示仍由各自调用方决定。
    void logDiagnostics(const std::vector<core::Diagnostic> &diagnostics);
}
