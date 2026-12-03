#include "PrimitiveMeshes.h"

#include "scene_state.h"

#include <glm/glm.hpp>

#include <numbers>
#include <utility>
#include <vector>

namespace urdf_renderer::render::primitives
{
    namespace
    {
        constexpr float kPi = std::numbers::pi;
        constexpr float kHalfHeight = 0.5f; // 单位圆柱的 z 半高

        // uv 预留给纹理；网格、坐标轴等无纹理网格使用默认值即可。
        void appendVertex(std::vector<float> &vertices, const glm::vec3 &position,
                          const glm::vec3 &normal, const glm::vec2 &uv = glm::vec2(0.0f))
        {
            vertices.insert(vertices.end(), {position.x, position.y, position.z,
                                             normal.x, normal.y, normal.z,
                                             uv.x, uv.y});
        }
    }

    std::vector<float> box()
    {
        // 单位立方体（边长 1，范围 ±0.5）：按 6 个面循环生成，u×v=d 保证从盒外看是逆时针。
        std::vector<float> vertices;
        vertices.reserve(6 * 6 * kFloatsPerVertex); // 6 面 × 每面 2 三角形 × 3 顶点

        for (int axis = 0; axis < 3; ++axis)
        {
            for (const int sign : {-1, 1})
            {
                glm::vec3 d(0.0f);
                d[axis] = static_cast<float>(sign);

                // 循环取轴：x×y=z、y×z=x、z×x=y；负方向交换 u/v 得到 u×v=-d。
                glm::vec3 u(0.0f), v(0.0f);
                u[(axis + 1) % 3] = 1.0f;
                v[(axis + 2) % 3] = 1.0f;
                if (sign < 0)
                    std::swap(u, v);

                // 面中心 0.5·d，四角为 ±0.5·u ±0.5·v；a/b 从 -1 到 1，映射成 [0,1] 的面内 uv。
                auto corner = [&](float a, float b)
                {
                    return 0.5f * (d + a * u + b * v);
                };
                auto faceUV = [](float a, float b)
                {
                    return glm::vec2(0.5f * (a + 1.0f), 0.5f * (b + 1.0f));
                };

                appendVertex(vertices, corner(-1.0f, -1.0f), d, faceUV(-1.0f, -1.0f));
                appendVertex(vertices, corner(1.0f, -1.0f), d, faceUV(1.0f, -1.0f));
                appendVertex(vertices, corner(1.0f, 1.0f), d, faceUV(1.0f, 1.0f));
                appendVertex(vertices, corner(-1.0f, -1.0f), d, faceUV(-1.0f, -1.0f));
                appendVertex(vertices, corner(1.0f, 1.0f), d, faceUV(1.0f, 1.0f));
                appendVertex(vertices, corner(-1.0f, 1.0f), d, faceUV(-1.0f, 1.0f));
            }
        }
        return vertices;
    }

    std::vector<float> sphere()
    {
        constexpr int kStacks = 16; // 纬度分段：θ 从 0（+Z 极点）到 π（-Z 极点）
        constexpr int kSlices = 32; // 经度分段：φ 绕 Z 一周

        std::vector<float> vertices;
        vertices.reserve(kStacks * kSlices * 6 * kFloatsPerVertex);

        auto position = [](float theta, float phi)
        {
            return glm::vec3(std::sin(theta) * std::cos(phi),
                             std::sin(theta) * std::sin(phi),
                             std::cos(theta));
        };

        // 经度 φ 映射到 u、纬度 θ 映射到 v（+Z 极点 v=1，-Z 极点 v=0）。
        auto uv = [](float theta, float phi)
        {
            return glm::vec2(phi / (2.0f * kPi), 1.0f - theta / kPi);
        };

        for (int i = 0; i < kStacks; ++i)
        {
            const float theta0 = kPi * static_cast<float>(i) / kStacks;
            const float theta1 = kPi * static_cast<float>(i + 1) / kStacks;
            for (int j = 0; j < kSlices; ++j)
            {
                const float phi0 = 2.0f * kPi * static_cast<float>(j) / kSlices;
                const float phi1 = 2.0f * kPi * static_cast<float>(j + 1) / kSlices;

                const glm::vec3 a = position(theta0, phi0);
                const glm::vec3 b = position(theta1, phi0);
                const glm::vec3 c = position(theta1, phi1);
                const glm::vec3 d = position(theta0, phi1);

                // 单位球上位置即法线；这个顶点顺序从球外看是逆时针。
                appendVertex(vertices, a, a, uv(theta0, phi0));
                appendVertex(vertices, b, b, uv(theta1, phi0));
                appendVertex(vertices, c, c, uv(theta1, phi1));
                appendVertex(vertices, a, a, uv(theta0, phi0));
                appendVertex(vertices, c, c, uv(theta1, phi1));
                appendVertex(vertices, d, d, uv(theta0, phi1));
            }
        }
        return vertices;
    }

    std::vector<float> cylinder()
    {
        constexpr int kSegments = 32;

        std::vector<float> vertices;
        vertices.reserve(kSegments * 12 * kFloatsPerVertex); // 每段：侧面 6 + 两个盖各 3

        auto ring = [](float phi)
        {
            return glm::vec3(std::cos(phi), std::sin(phi), 0.0f);
        };

        // 端盖按圆形平面映射：单位圆 → [0,1]²，圆心为 (0.5, 0.5)。
        auto capUV = [](const glm::vec3 &p)
        {
            return glm::vec2(0.5f * p.x + 0.5f, 0.5f * p.y + 0.5f);
        };

        for (int j = 0; j < kSegments; ++j)
        {
            const float phi0 = 2.0f * kPi * static_cast<float>(j) / kSegments;
            const float phi1 = 2.0f * kPi * static_cast<float>(j + 1) / kSegments;

            const glm::vec3 n0 = ring(phi0); // 侧面法线沿径向
            const glm::vec3 n1 = ring(phi1);
            const glm::vec3 b0(n0.x, n0.y, -kHalfHeight);
            const glm::vec3 b1(n1.x, n1.y, -kHalfHeight);
            const glm::vec3 t0(n0.x, n0.y, kHalfHeight);
            const glm::vec3 t1(n1.x, n1.y, kHalfHeight);

            // 侧面：b0 → b1 → t1 → t0，从圆柱外看是逆时针；u 沿圆周、v 沿高度。
            const glm::vec2 uv0(phi0 / (2.0f * kPi), 0.0f);
            const glm::vec2 uv1(phi1 / (2.0f * kPi), 0.0f);
            const glm::vec2 uv0_top(uv0.x, 1.0f);
            const glm::vec2 uv1_top(uv1.x, 1.0f);

            appendVertex(vertices, b0, n0, uv0);
            appendVertex(vertices, b1, n1, uv1);
            appendVertex(vertices, t1, n1, uv1_top);
            appendVertex(vertices, b0, n0, uv0);
            appendVertex(vertices, t1, n1, uv1_top);
            appendVertex(vertices, t0, n0, uv0_top);

            // 底面法线 -Z：中心 → 下一段 → 当前段。
            appendVertex(vertices, glm::vec3(0.0f, 0.0f, -kHalfHeight),
                         glm::vec3(0.0f, 0.0f, -1.0f), glm::vec2(0.5f, 0.5f));
            appendVertex(vertices, b1, glm::vec3(0.0f, 0.0f, -1.0f), capUV(b1));
            appendVertex(vertices, b0, glm::vec3(0.0f, 0.0f, -1.0f), capUV(b0));

            // 顶面法线 +Z：中心 → 当前段 → 下一段。
            appendVertex(vertices, glm::vec3(0.0f, 0.0f, kHalfHeight),
                         glm::vec3(0.0f, 0.0f, 1.0f), glm::vec2(0.5f, 0.5f));
            appendVertex(vertices, t0, glm::vec3(0.0f, 0.0f, 1.0f), capUV(t0));
            appendVertex(vertices, t1, glm::vec3(0.0f, 0.0f, 1.0f), capUV(t1));
        }
        return vertices;
    }

    std::vector<float> grid()
    {
        constexpr float kHalf = 100.0f; // ±100m
        const glm::vec3 up(0.0f, 0.0f, 1.0f);

        const glm::vec3 a(-kHalf, -kHalf, 0.0f);
        const glm::vec3 b(kHalf, -kHalf, 0.0f);
        const glm::vec3 c(kHalf, kHalf, 0.0f);
        const glm::vec3 d(-kHalf, kHalf, 0.0f);

        std::vector<float> vertices;
        vertices.reserve(6 * kFloatsPerVertex);

        // 两个三角形，从 +Z 方向看逆时针，与背面剔除设置一致。
        // 法线与 uv 对网格着色器没有意义，占位即可。
        appendVertex(vertices, a, up);
        appendVertex(vertices, b, up);
        appendVertex(vertices, c, up);
        appendVertex(vertices, a, up);
        appendVertex(vertices, c, up);
        appendVertex(vertices, d, up);
        return vertices;
    }

    std::vector<float> axes()
    {
        const glm::vec3 origin(0.0f);
        const glm::vec3 no_normal(0.0f);

        std::vector<float> vertices;
        vertices.reserve(3 * 2 * kFloatsPerVertex);

        // 三根轴线各一条线段，法线与 uv 填 0（轴着色器不读取）。
        appendVertex(vertices, origin, no_normal);
        appendVertex(vertices, glm::vec3(scene::kAxisLength, 0.0f, 0.0f), no_normal);
        appendVertex(vertices, origin, no_normal);
        appendVertex(vertices, glm::vec3(0.0f, scene::kAxisLength, 0.0f), no_normal);
        appendVertex(vertices, origin, no_normal);
        appendVertex(vertices, glm::vec3(0.0f, 0.0f, scene::kAxisLength), no_normal);
        return vertices;
    }
}
