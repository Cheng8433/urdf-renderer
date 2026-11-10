#pragma once

#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif

#include <glm/glm.hpp>
#include <glm/gtx/string_cast.hpp>

#include <format>
#include <iostream>
#include <stdexcept>
#include <string>

namespace urdf_renderer::core::kinematics
{
    inline glm::dmat3 rpy_to_R(double roll, double pitch, double yaw)
    {
        const double cr = glm::cos(roll), sr = glm::sin(roll);
        const double cp = glm::cos(pitch), sp = glm::sin(pitch);
        const double cy = glm::cos(yaw), sy = glm::sin(yaw);

        const glm::dmat3 rx(
            1.0, 0.0, 0.0,
            0.0, cr, sr,
            0.0, -sr, cr);

        const glm::dmat3 ry(
            cp, 0.0, -sp,
            0.0, 1.0, 0.0,
            sp, 0.0, cp);

        const glm::dmat3 rz(
            cy, sy, 0.0,
            -sy, cy, 0.0,
            0.0, 0.0, 1.0);

        return rz * ry * rx;
    }

    inline glm::dmat3 axis_angle(const glm::dvec3 &axis, double angle)
    {
        const double n = glm::length(axis);
        if (n == 0.0)
            throw std::invalid_argument("axis 不能是零向量");

        const glm::dvec3 k = axis / n;
        return glm::dmat3_cast(glm::angleAxis(angle, k));
    }

    inline glm::dmat4 make_T(const glm::dmat3 &R, const glm::dvec3 &t)
    {
        return glm::dmat4(
            glm::dvec4(R[0], 0.0),
            glm::dvec4(R[1], 0.0),
            glm::dvec4(R[2], 0.0),
            glm::dvec4(t, 1.0));
    }

    inline glm::dvec3 transform_point(const glm::dmat4 &T, const glm::dvec3 &p)
    {
        const glm::dvec4 q = T * glm::dvec4(p, 1.0);
        return glm::dvec3(q);
    }

    inline std::string fmt(double x)
    {
        std::string s = std::format("{:.4f}", x);
        if (s == "0.0000" || s == "-0.0000")
            return std::string("0.0000");
        return s;
    }

    template <typename T>
    void print_glm(const T &mat)
    {
        std::cout << glm::to_string(mat) << std::endl;
    }
}
