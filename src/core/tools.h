#pragma once

// gtx/string_cast.hpp（printf / to_string）在 GLM 1.0 里属于实验特性，
// 不显式开这个宏会直接 #error。必须放在任何 glm/gtx 头之前，且带着向外传播。
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif

#include <glm/glm.hpp>
#include <glm/gtx/string_cast.hpp>
#include <stdexcept>
#include <format>
#include <iostream>
#include <string>

namespace urdf_renderer::core::tools
{

    // 线性代数
    inline glm::mat3 rpy_to_R(float roll, float pitch, float yaw)
    {
        float cr = glm::cos(roll), sr = glm::sin(roll);
        float cp = glm::cos(pitch), sp = glm::sin(pitch);
        float cy = glm::cos(yaw), sy = glm::sin(yaw);

        glm::mat3 rx( // 按列填充
            1.0f, 0.0f, 0.0f,
            0.0f, cr, sr,
            0.0f, -sr, cr);

        glm::mat3 ry(
            cp, 0.0f, -sp,
            0.0f, 1.0f, 0.0f,
            sp, 0.0f, cp);

        glm::mat3 rz(
            cy, sy, 0.0f,
            -sy, cy, 0.0f,
            0.0f, 0.0f, 1.0f);

        return rz * ry * rx; // R = Rz(yaw) * Ry(pitch) * Rx(roll)
    }

    inline glm::mat3 axis_angle(const glm::vec3 &axis, float angle)
    {
        float n = glm::length(axis);
        if (n == 0.0f)
            throw std::invalid_argument("axis 不能是零向量");

        glm::vec3 k = axis / n;
        return glm::mat3_cast(glm::angleAxis(angle, k));
    }
    inline glm::mat4 make_T(const glm::mat3 &R, const glm::vec3 &t)
    {
        return glm::mat4(
            glm::vec4(R[0], 0.0f), // 第 0 列 = R 的第 0 列，底部补 0
            glm::vec4(R[1], 0.0f), // 第 1 列
            glm::vec4(R[2], 0.0f), // 第 2 列
            glm::vec4(t, 1.0f)     // 第 3 列 = 平移，底部是 1
        );
    }

    inline glm::vec3 transform_point(const glm::mat4 &T, const glm::vec3 &p)
    {
        glm::vec4 q = T * glm::vec4(p, 1.0f); // w=1 表示“点”
        return glm::vec3(q);                  // 取前三分量
    }
    inline std::string fmt(float x)
    {
        std::string s = std::format("{:.4f}", x);
        if (s == "0.0000" || s == "-0.0000")
        {
            return std::string("0.0000");
        }
        return s;
    }
    template <typename T>
    void print_glm(const T &mat)
    {
        std::cout << glm::to_string(mat) << std::endl;
    }

}
