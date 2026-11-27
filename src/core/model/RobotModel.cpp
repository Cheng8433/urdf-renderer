#include "model/RobotModel.h"

#include <set>
#include <type_traits>

namespace urdf_renderer::core
{
    Geomtype getGeometryType(const Geometry &geometry)
    {
        return std::visit(
            [](const auto &shape) -> Geomtype
            {
                using T = std::decay_t<decltype(shape)>;
                if constexpr (std::is_same_v<T, BoxGeometry>)
                    return Geomtype::Box;
                else if constexpr (std::is_same_v<T, SphereGeometry>)
                    return Geomtype::Sphere;
                else if constexpr (std::is_same_v<T, CylinderGeometry>)
                    return Geomtype::Cylinder;
                else
                    return Geomtype::Mesh;
            },
            geometry.shape);
    }

    const std::string &RobotModel::getName() const
    {
        return name;
    }

    const Link *RobotModel::getRootLink() const
    {
        return getLink(root_link);
    }

    const Link *RobotModel::getLink(const std::string &link_name) const
    {
        auto it = links.find(link_name);
        return it != links.end() ? &it->second : nullptr;
    }

    const Joint *RobotModel::getJoint(const std::string &joint_name) const
    {
        auto it = joints.find(joint_name);
        return it != joints.end() ? &it->second : nullptr;
    }

    const Material *RobotModel::getMaterial(const std::string &material_name) const
    {
        auto it = materials.find(material_name);
        return it != materials.end() ? &it->second : nullptr;
    }

    const std::vector<std::string> &RobotModel::getChildJointNames(const std::string &link_name) const
    {
        static const std::vector<std::string> empty;
        auto it = child_joint_names.find(link_name);
        return it != child_joint_names.end() ? it->second : empty;
    }

    std::vector<std::string> RobotModel::findRootLinks() const
    {
        std::set<std::string> child_links;
        for (const auto &[joint_name, joint] : joints)
            child_links.insert(joint.child_link);

        std::vector<std::string> roots;
        for (const auto &[link_name, link] : links)
        {
            if (!child_links.contains(link_name))
                roots.push_back(link_name);
        }
        return roots;
    }
}
