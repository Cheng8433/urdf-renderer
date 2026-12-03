#pragma once

#include "kinematics/Transform.h"
#include "model/RobotModel.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <unordered_map>

namespace urdf_renderer::scene
{
    // 所有 visual 世界包围盒的最低点，作为地面网格高度。
    // 几何体以自身 origin 为中心，旋转后最低点各不相同，这里逐类型求精确值；
    // <mesh> 的尺寸要解析模型文件才知道，这一层拿不到 MeshData，暂不参与包围盒。
    // 无 visual 时返回 0。
    inline double computeGroundZ(const core::RobotModel &model,
                                 const std::unordered_map<std::string, glm::dmat4> &world)
    {
        double min_z = std::numeric_limits<double>::infinity();

        for (const auto &[link_name, link] : model.links)
        {
            const auto it = world.find(link_name);
            if (it == world.end())
                continue;

            for (const core::Visual &visual : link.visuals)
            {
                const glm::dmat4 T = it->second * core::kinematics::originToT(visual.origin);
                const double center_z = (T * glm::dvec4(0.0, 0.0, 0.0, 1.0)).z;

                switch (core::getGeometryType(visual.geometry))
                {
                case core::Geomtype::Box:
                {
                    // 旋转后的 AABB：变换 8 个角点取最小 z。
                    const glm::dvec3 half =
                        std::get<core::BoxGeometry>(visual.geometry.shape).size * 0.5;
                    for (int ix : {-1, 1})
                        for (int iy : {-1, 1})
                            for (int iz : {-1, 1})
                            {
                                const double z = (T * glm::dvec4(half.x * ix, half.y * iy,
                                                                 half.z * iz, 1.0))
                                                     .z;
                                min_z = std::min(min_z, z);
                            }
                    break;
                }
                case core::Geomtype::Sphere:
                {
                    // 球旋转不变，最低点 = 球心 z − 半径。
                    const double r = std::get<core::SphereGeometry>(visual.geometry.shape).radius;
                    min_z = std::min(min_z, center_z - r);
                    break;
                }
                case core::Geomtype::Cylinder:
                {
                    // 圆柱轴向为局部 Z：最低点 = 轴心 z − r·|Z 轴水平分量| − |Z 轴 z 分量|·L/2。
                    const auto &cyl = std::get<core::CylinderGeometry>(visual.geometry.shape);
                    const glm::dmat3 R(T);
                    const double horizontal = std::hypot(R[2][0], R[2][1]);
                    min_z = std::min(min_z, center_z - cyl.radius * horizontal -
                                                std::abs(R[2][2]) * cyl.length * 0.5);
                    break;
                }
                case core::Geomtype::Mesh:
                    // 见函数头注释：文件网格暂不参与包围盒，地面可能与其相交。
                    continue;
                }
            }
        }

        return std::isfinite(min_z) ? min_z : 0.0;
    }
}
