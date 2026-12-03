#pragma once

#include "model/RobotModel.h"

namespace urdf_renderer::app
{
    // 不读文件的调试模型：一个底面贴地的橙色盒子，用于验证 FK → 世界位姿 → GPU 绘制链路。
    core::RobotModel makeDebugModel();
}
