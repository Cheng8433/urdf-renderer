#pragma once

#include "diagnostic/Diagnostic.h"
#include "model/RobotModel.h"

#include <vector>

namespace urdf_renderer::core
{
    // 负责解析之后的全部模型级检查：引用完整性、根 link、结构环/断连、mimic 有效性。
    // 同时做两处必要的降级修复
    // - 断开无效 mimic（目标不存在 / 指向自身 / 成环），只告警不阻断加载；
    // - 唯一根时写入 robot.root_link。
    // 解析器不参与这些判断，只报告需要 XML 行号的错误。
    bool validate(RobotModel &robot, std::vector<Diagnostic> &diagnostics);
}
