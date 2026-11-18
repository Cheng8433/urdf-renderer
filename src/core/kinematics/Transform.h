#pragma once

#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/string_cast.hpp>
#include "model/RobotModel.h"

#include <format>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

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
        // GLM 没有 dmat3_cast；mat3_cast 是模板，dquat 会自动推出 dmat3。
        return glm::mat3_cast(glm::angleAxis(angle, k));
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
    inline glm::dmat4 originToT(const Origin &origin)
    {
        return make_T(rpy_to_R(origin.rpy.x, origin.rpy.y, origin.rpy.z), origin.xyz);
    }

    // 关节实际角度/位移。mimic 关节的值由主关节推出，忽略 jointPositions 里的同名项。
    inline double jointValue(const RobotModel &model,
                             const std::string &joint_name,
                             const std::unordered_map<std::string, double> &joint_positions,
                             int depth = 0)
    {
        const Joint *joint = model.getJoint(joint_name);
        if (joint == nullptr)
            return 0.0;

        if (joint->mimic.has_value())
        {
            if (depth >= 8)
                throw std::invalid_argument("mimic 链存在环或过深: " + joint_name);
            return joint->mimic->multiplier *
                       jointValue(model, joint->mimic->joint, joint_positions, depth + 1) +
                   joint->mimic->offset;
        }

        const auto it = joint_positions.find(joint_name);
        return it != joint_positions.end() ? it->second : 0.0; // 未配置的关节视为 0
    }

    // 关节自身的运动，作用在 child link 上（不含 origin）。
    inline glm::dmat4 jointMotionT(const Joint &joint, double q)
    {
        switch (joint.type)
        {
        case JointType::Revolute:
        case JointType::Continuous:
            return make_T(axis_angle(joint.axis.xyz, q), glm::dvec3(0.0));
        case JointType::Prismatic:
        {
            const double n = glm::length(joint.axis.xyz);
            if (n == 0.0)
                throw std::invalid_argument("prismatic 关节 axis 不能是零向量: " + joint.name);
            return make_T(glm::dmat3(1.0), joint.axis.xyz / n * q);
        }
        case JointType::Fixed:
        case JointType::Floating: // TODO: 6 自由度，当前只当刚体
        case JointType::Planar:   // TODO: 平面 3 自由度，当前只当刚体
            return glm::dmat4(1.0);
        }
        return glm::dmat4(1.0);
    }

    // 从 root_link 逐级相乘得到每个 link 的世界位姿：
    // T_world(child) = T_world(parent) · T_origin(joint) · M(q)
    inline std::unordered_map<std::string, glm::dmat4>
    computeWorldTransforms(const RobotModel &model,
                           const std::unordered_map<std::string, double> &joint_positions)
    {
        std::unordered_map<std::string, glm::dmat4> world;
        if (model.root_link.empty())
            return world;

        world.emplace(model.root_link, glm::dmat4(1.0));

        std::vector<std::string> pending{model.root_link};
        while (!pending.empty())
        {
            const std::string link_name = std::move(pending.back());
            pending.pop_back();

            const glm::dmat4 T_parent = world.at(link_name);
            for (const std::string &joint_name : model.getChildJointNames(link_name))
            {
                const Joint *joint = model.getJoint(joint_name);
                if (joint == nullptr)
                    continue;

                const double q = jointValue(model, joint_name, joint_positions);
                
                const glm::dmat4 T_child =
                    T_parent * originToT(joint->origin) * jointMotionT(*joint, q);

                // 合法 URDF 是树：每个 link 至多一个父关节；异常模型保留先到者，避免重复展开。
                if (world.emplace(joint->child_link, T_child).second)
                    pending.push_back(joint->child_link);
            }
        }
        return world;
    }
}
