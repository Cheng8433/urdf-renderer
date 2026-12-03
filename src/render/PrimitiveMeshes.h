#pragma once

#include <vector>

namespace urdf_renderer::render
{
    // 顶点格式统一为 position(3) + normal(3) + uv(2)，与 GPU 上传的步长一致。
    inline constexpr int kFloatsPerVertex = 8;

    // 程序化网格：只负责生成 CPU 顶点数据，上传与绘制由 Renderer 完成。
    namespace primitives
    {
        std::vector<float> box();      // 单位立方体：边长 1，中心在原点
        std::vector<float> sphere();   // 单位球：半径 1，中心在原点
        std::vector<float> cylinder(); // 单位圆柱：半径 1、高 1，轴向 Z
        std::vector<float> grid();     // z=0 的地面 quad（±100m），图案由片元着色器生成
        std::vector<float> axes();     // 原点出发的 X/Y/Z 三根轴线（GL_LINES）
    }
}
