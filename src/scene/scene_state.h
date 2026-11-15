#pragma once

#include <string>
#include <unordered_map>

namespace urdf_renderer::scene
{
    // 运行期可变状态，与只读的 RobotModel 分开存放。
    // 只放当前确定要用的字段，后续随功能增加，不预建空框架。
    struct SceneState
    {
        // 关节配置 q，按关节名索引。
        // 单位与 URDF 一致：revolute / continuous 为弧度，prismatic 为米。
        std::unordered_map<std::string, double> jointPositions;

        // 显示开关
        bool showVisual{true};
        bool showCollision{false};
        bool showAxes{true};
        bool showGrid{true};
    };
}
