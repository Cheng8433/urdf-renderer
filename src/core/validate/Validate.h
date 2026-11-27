#pragma once

#include "diagnostic/Diagnostic.h"
#include "model/RobotModel.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace urdf_renderer::core
{
    // 解析期的 XML 行号侧表。RobotModel 不保存行号（行号只属于 XML 文档），
    // parser 沿节点走时顺手记录，validate 报错时按名字回查。
    // 手工构造的模型可传空表，行号退化为 0。
    struct SourceLines
    {
        int robot = 0;
        std::unordered_map<std::string, int> links;
        std::unordered_map<std::string, int> joints;

        int linkLine(const std::string &name) const;
        int jointLine(const std::string &name) const;
    };

    // 负责解析之后的全部模型级检查：引用完整性、根 link、结构环/断连、mimic 有效性。
    // 同时做两处必要的降级修复
    // - 断开无效 mimic（目标不存在 / 指向自身 / 成环），只告警不阻断加载；
    // - 唯一根时写入 robot.root_link。
    // 解析器不参与这些判断，只报告需要 XML 行号的错误。
    bool validate(RobotModel &robot, const SourceLines &lines, std::vector<Diagnostic> &diagnostics);
}
