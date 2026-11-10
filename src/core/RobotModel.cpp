#include "RobotModel.h"
#include "tinyxml2.h"
#include "Log.h"

#include <glm/glm.hpp>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include <filesystem>
#include <system_error>
#include <fstream>
#include <sstream>
#include <set>
#include <utility>

namespace urdf_renderer::core
{
    using namespace tinyxml2;
    // 私有工具函数都定义在这里，声明已在 RobotModel.h 中

    namespace
    {
        std::optional<std::string> requiredAttr(const XMLElement &el, const char *key)
        {
            const char *value = el.Attribute(key);
            if (!value || *value == '\0')
                return std::nullopt;
            return std::string(value);
        }

        std::optional<JointType> jointTypeFromString(const std::string &value)
        {
            if (value == "revolute")
                return JointType::Revolute;
            if (value == "continuous")
                return JointType::Continuous;
            if (value == "prismatic")
                return JointType::Prismatic;
            if (value == "fixed")
                return JointType::Fixed;
            if (value == "floating")
                return JointType::Floating;
            if (value == "planar")
                return JointType::Planar;
            return std::nullopt;
        }

        template <std::size_t N>
        std::optional<std::array<float, N>> parseNumbers(const char *text)
        {
            if (!text || *text == '\0')
                return std::nullopt;

            std::array<float, N> values{};
            const char *first = text;
            const char *last = text + std::strlen(text);

            for (std::size_t i = 0; i < N; ++i)
            {
                while (first != last && std::isspace(static_cast<unsigned char>(*first)))
                    ++first;
                if (first == last)
                    return std::nullopt;

                float value{};
                auto [ptr, ec] = std::from_chars(first, last, value);
                if (ec != std::errc{})
                    return std::nullopt;

                values[i] = value;
                first = ptr;
            }

            while (first != last && std::isspace(static_cast<unsigned char>(*first)))
                ++first;
            if (first != last)
                return std::nullopt;

            return values;
        }

        std::optional<float> parseFloat(const char *text)
        {
            auto values = parseNumbers<1>(text);
            if (!values)
                return std::nullopt;
            return (*values)[0];
        }

        std::optional<glm::vec3> parseVec3(const char *text)
        {
            auto values = parseNumbers<3>(text);
            if (!values)
                return std::nullopt;
            return glm::vec3((*values)[0], (*values)[1], (*values)[2]);
        }

        std::optional<glm::vec4> parseVec4(const char *text)
        {
            auto values = parseNumbers<4>(text);
            if (!values)
                return std::nullopt;
            return glm::vec4((*values)[0], (*values)[1], (*values)[2], (*values)[3]);
        }

        bool optionalFloatAttr(const XMLElement &el, const char *key, float &out)
        {
            const char *text = el.Attribute(key);
            if (!text)
                return true;

            auto value = parseFloat(text);
            if (!value)
                return false;

            out = *value;
            return true;
        }

        bool requiredFloatAttr(const XMLElement &el, const char *key, float &out)
        {
            const char *text = el.Attribute(key);
            if (!text)
                return false;

            auto value = parseFloat(text);
            if (!value)
                return false;

            out = *value;
            return true;
        }
    }

    std::optional<Link> RobotModel::parseLink(const XMLElement &link)
    {
        auto name = requiredAttr(link, "name");
        if (!name)
        {
            spdlog::error("parseLink: <link> 缺少 name 属性（第 {} 行）", link.GetLineNum());
            return std::nullopt;
        }

        Link res;
        res.name = std::move(*name);

        if (const XMLElement *inertial_xml = link.FirstChildElement("inertial"))
        {
            auto inertial = parseInertial(*inertial_xml);
            if (!inertial)
            {
                spdlog::error("parseLink: link '{}' 的 <inertial> 解析失败（第 {} 行）",
                              res.name, inertial_xml->GetLineNum());
                return std::nullopt;
            }
            res.inertial = std::move(*inertial);
        }

        for (const XMLElement *visual_xml = link.FirstChildElement("visual");
             visual_xml;
             visual_xml = visual_xml->NextSiblingElement("visual"))
        {
            auto visual = parseVisual(*visual_xml);
            if (!visual)
            {
                spdlog::error("parseLink: link '{}' 的 <visual> 解析失败（第 {} 行）",
                              res.name, visual_xml->GetLineNum());
                return std::nullopt;
            }
            res.visuals.push_back(std::move(*visual));
        }

        for (const XMLElement *collision_xml = link.FirstChildElement("collision");
             collision_xml;
             collision_xml = collision_xml->NextSiblingElement("collision"))
        {
            auto collision = parseCollision(*collision_xml);
            if (!collision)
            {
                spdlog::error("parseLink: link '{}' 的 <collision> 解析失败（第 {} 行）",
                              res.name, collision_xml->GetLineNum());
                return std::nullopt;
            }
            res.collisions.push_back(std::move(*collision));
        }

        return res;
    }

    std::optional<Joint> RobotModel::parseJoint(const XMLElement &joint)
    {
        auto name = requiredAttr(joint, "name");
        if (!name)
        {
            spdlog::error("parseJoint: <joint> 缺少 name 属性（第 {} 行）", joint.GetLineNum());
            return std::nullopt;
        }

        Joint res;
        res.name = std::move(*name);

        auto jointType = requiredAttr(joint, "type");
        if (!jointType)
        {
            spdlog::error("parseJoint: <joint> 缺少 type 属性（第 {} 行）", joint.GetLineNum());
            return std::nullopt;
        }

        auto type = jointTypeFromString(*jointType);
        if (!type)
        {
            spdlog::error("parseJoint: joint '{}' 的 type '{}' 无效（第 {} 行）",
                          res.name, *jointType, joint.GetLineNum());
            return std::nullopt;
        }
        res.type = *type;

        const XMLElement *parent_xml = joint.FirstChildElement("parent");
        if (!parent_xml)
        {
            spdlog::error("parseJoint: <joint> 缺少 parent 子组件（第 {} 行）", joint.GetLineNum());
            return std::nullopt;
        }
        auto parent = requiredAttr(*parent_xml, "link");
        if (!parent)
        {
            spdlog::error("parseJoint: <joint>/<parent> 缺少 link 属性（第 {} 行）", parent_xml->GetLineNum());
            return std::nullopt;
        }
        res.parent_link = std::move(*parent);

        const XMLElement *child_xml = joint.FirstChildElement("child");
        if (!child_xml)
        {
            spdlog::error("parseJoint: <joint> 缺少 child 子组件（第 {} 行）", joint.GetLineNum());
            return std::nullopt;
        }
        auto child = requiredAttr(*child_xml, "link");
        if (!child)
        {
            spdlog::error("parseJoint: <joint>/<child> 缺少 link 属性（第 {} 行）", child_xml->GetLineNum());
            return std::nullopt;
        }
        res.child_link = std::move(*child);

        if (const XMLElement *origin_xml = joint.FirstChildElement("origin"))
        {
            auto origin = parseOrigin(*origin_xml);
            if (!origin)
            {
                spdlog::error("parseJoint: '{}' 的 <origin> 解析失败（第 {} 行）",
                              res.name, origin_xml->GetLineNum());
                return std::nullopt;
            }
            res.origin = std::move(*origin);
        }

        if (const XMLElement *axis_xml = joint.FirstChildElement("axis"))
        {
            auto axis = parseAxis(*axis_xml);
            if (!axis)
            {
                spdlog::error("parseJoint: '{}' 的 <axis> 解析失败（第 {} 行）",
                              res.name, axis_xml->GetLineNum());
                return std::nullopt;
            }
            res.axis = std::move(*axis);
        }

        if (const XMLElement *limit_xml = joint.FirstChildElement("limit"))
        {
            auto limit = parseJointLimit(*limit_xml);
            if (!limit)
            {
                spdlog::error("parseJoint: '{}' 的 <limit> 解析失败（第 {} 行）",
                              res.name, limit_xml->GetLineNum());
                return std::nullopt;
            }
            res.limit = std::move(*limit);
        }
        else if (res.type == JointType::Revolute || res.type == JointType::Prismatic)
        {
            spdlog::error("parseJoint: joint '{}' 是 revolute/prismatic 类型但缺少 <limit>（第 {} 行）",
                          res.name, joint.GetLineNum());
            return std::nullopt;
        }

        return res;
    }
    std::optional<Origin> RobotModel::parseOrigin(const XMLElement &origin)
    {
        Origin res;

        if (const char *xyz = origin.Attribute("xyz"))
        {
            auto value = parseVec3(xyz);
            if (!value)
            {
                spdlog::error("parseOrigin: <origin> 的 xyz 无效（第 {} 行）", origin.GetLineNum());
                return std::nullopt;
            }
            res.xyz = *value;
        }

        if (const char *rpy = origin.Attribute("rpy"))
        {
            auto value = parseVec3(rpy);
            if (!value)
            {
                spdlog::error("parseOrigin: <origin> 的 rpy 无效（第 {} 行）", origin.GetLineNum());
                return std::nullopt;
            }
            res.rpy = *value;
        }

        return res;
    }

    std::optional<Axis> RobotModel::parseAxis(const XMLElement &axis)
    {
        Axis res;

        if (const char *xyz = axis.Attribute("xyz"))
        {
            auto value = parseVec3(xyz);
            if (!value)
            {
                spdlog::error("parseAxis: <axis> 的 xyz 无效（第 {} 行）", axis.GetLineNum());
                return std::nullopt;
            }
            res.xyz = *value;
        }

        return res;
    }

    std::optional<JointLimits> RobotModel::parseJointLimit(const XMLElement &jointLimits)
    {
        JointLimits res;

        if (!optionalFloatAttr(jointLimits, "lower", res.lower) ||
            !optionalFloatAttr(jointLimits, "upper", res.upper) ||
            !optionalFloatAttr(jointLimits, "effort", res.effort) ||
            !optionalFloatAttr(jointLimits, "velocity", res.velocity))
        {
            spdlog::error("parseJointLimit: <limit> 存在无效数值（第 {} 行）", jointLimits.GetLineNum());
            return std::nullopt;
        }

        return res;
    }

    std::optional<Inertial> RobotModel::parseInertial(const XMLElement &inertial)
    {
        Inertial res;

        if (const XMLElement *origin_xml = inertial.FirstChildElement("origin"))
        {
            auto origin = parseOrigin(*origin_xml);
            if (!origin)
            {
                spdlog::error("parseInertial: <inertial>/<origin> 解析失败（第 {} 行）", origin_xml->GetLineNum());
                return std::nullopt;
            }
            res.origin = std::move(*origin);
        }

        const XMLElement *mass_xml = inertial.FirstChildElement("mass");
        if (!mass_xml)
        {
            spdlog::error("parseInertial: <inertial> 缺少 <mass>（第 {} 行）", inertial.GetLineNum());
            return std::nullopt;
        }

        auto mass = requiredAttr(*mass_xml, "value");
        auto mass_value = mass ? parseFloat(mass->c_str()) : std::nullopt;
        if (!mass_value || !std::isfinite(*mass_value) || *mass_value < 0.0f)
        {
            spdlog::error("parseInertial: <mass> 的 value 无效（第 {} 行）", mass_xml->GetLineNum());
            return std::nullopt;
        }
        res.mass = *mass_value;

        const XMLElement *inertia_xml = inertial.FirstChildElement("inertia");
        if (!inertia_xml)
        {
            spdlog::error("parseInertial: <inertial> 缺少 <inertia>（第 {} 行）", inertial.GetLineNum());
            return std::nullopt;
        }

        float ixx{}, ixy{}, ixz{}, iyy{}, iyz{}, izz{};
        if (!requiredFloatAttr(*inertia_xml, "ixx", ixx) ||
            !requiredFloatAttr(*inertia_xml, "ixy", ixy) ||
            !requiredFloatAttr(*inertia_xml, "ixz", ixz) ||
            !requiredFloatAttr(*inertia_xml, "iyy", iyy) ||
            !requiredFloatAttr(*inertia_xml, "iyz", iyz) ||
            !requiredFloatAttr(*inertia_xml, "izz", izz))
        {
            spdlog::error("parseInertial: <inertia> 缺少必要的惯性张量属性（第 {} 行）", inertia_xml->GetLineNum());
            return std::nullopt;
        }

        res.inertia = glm::mat3(
            ixx, ixy, ixz,
            ixy, iyy, iyz,
            ixz, iyz, izz);

        return res;
    }

    std::optional<Geometry> RobotModel::parseGeometry(const XMLElement &geometry)
    {
        const XMLElement *shape = geometry.FirstChildElement();
        if (!shape)
        {
            spdlog::error("parseGeometry: <geometry> 缺少形状元素（第 {} 行）", geometry.GetLineNum());
            return std::nullopt;
        }

        const std::string type = shape->Name();
        Geometry res;

        if (type == "box")
        {
            auto size = requiredAttr(*shape, "size");
            auto value = size ? parseVec3(size->c_str()) : std::nullopt;
            if (!value || !std::isfinite(value->x) || !std::isfinite(value->y) || !std::isfinite(value->z) ||
                value->x <= 0.0f || value->y <= 0.0f || value->z <= 0.0f)
            {
                spdlog::error("parseGeometry: <box> 的 size 无效（第 {} 行）", shape->GetLineNum());
                return std::nullopt;
            }
            res.type = Geomtype::Box;
            res.params = {value->x, value->y, value->z};
        }
        else if (type == "sphere")
        {
            auto radius_text = requiredAttr(*shape, "radius");
            auto radius = radius_text ? parseFloat(radius_text->c_str()) : std::nullopt;
            if (!radius || !std::isfinite(*radius) || *radius <= 0.0f)
            {
                spdlog::error("parseGeometry: <sphere> 的 radius 无效（第 {} 行）", shape->GetLineNum());
                return std::nullopt;
            }
            res.type = Geomtype::Sphere;
            res.params = {*radius};
        }
        else if (type == "cylinder")
        {
            auto radius_text = requiredAttr(*shape, "radius");
            auto length_text = requiredAttr(*shape, "length");
            auto radius = radius_text ? parseFloat(radius_text->c_str()) : std::nullopt;
            auto length = length_text ? parseFloat(length_text->c_str()) : std::nullopt;
            if (!radius || !length ||
                !std::isfinite(*radius) || !std::isfinite(*length) ||
                *radius <= 0.0f || *length <= 0.0f)
            {
                spdlog::error("parseGeometry: <cylinder> 的 radius/length 无效（第 {} 行）", shape->GetLineNum());
                return std::nullopt;
            }
            res.type = Geomtype::Cylinder;
            res.params = {*radius, *length};
        }
        else if (type == "mesh")
        {
            auto filename = requiredAttr(*shape, "filename");
            if (!filename)
            {
                spdlog::error("parseGeometry: <mesh> 缺少 filename 属性（第 {} 行）", shape->GetLineNum());
                return std::nullopt;
            }
            res.type = Geomtype::Mesh;
            res.filename = std::move(*filename);

            if (const char *scale_text = shape->Attribute("scale"))
            {
                auto scale = parseVec3(scale_text);
                if (!scale)
                {
                    spdlog::error("parseGeometry: <mesh> 的 scale 无效（第 {} 行）", shape->GetLineNum());
                    return std::nullopt;
                }
                res.scale = *scale;
            }
        }
        else
        {
            spdlog::error("parseGeometry: 未知的形状类型 '{}'（第 {} 行）", type, shape->GetLineNum());
            return std::nullopt;
        }

        return res;
    }

    std::optional<Visual> RobotModel::parseVisual(const XMLElement &visual)
    {
        Visual res;

        if (const char *name = visual.Attribute("name"))
            res.name = name;

        if (const XMLElement *origin_xml = visual.FirstChildElement("origin"))
        {
            auto origin = parseOrigin(*origin_xml);
            if (!origin)
            {
                spdlog::error("parseVisual: <visual>/<origin> 解析失败（第 {} 行）", origin_xml->GetLineNum());
                return std::nullopt;
            }
            res.origin = std::move(*origin);
        }

        const XMLElement *geometry_xml = visual.FirstChildElement("geometry");
        if (!geometry_xml)
        {
            spdlog::error("parseVisual: <visual> 缺少 <geometry>（第 {} 行）", visual.GetLineNum());
            return std::nullopt;
        }

        auto geometry = parseGeometry(*geometry_xml);
        if (!geometry)
        {
            spdlog::error("parseVisual: <visual>/<geometry> 解析失败（第 {} 行）", geometry_xml->GetLineNum());
            return std::nullopt;
        }
        res.geometry = std::move(*geometry);

        if (const XMLElement *material_xml = visual.FirstChildElement("material"))
        {
            auto material = parseMaterial(*material_xml);
            if (!material)
            {
                spdlog::error("parseVisual: <visual>/<material> 解析失败（第 {} 行）", material_xml->GetLineNum());
                return std::nullopt;
            }
            res.material = std::move(*material);
        }

        return res;
    }

    std::optional<Collision> RobotModel::parseCollision(const XMLElement &collision)
    {
        Collision res;

        if (const char *name = collision.Attribute("name"))
            res.name = name;

        if (const XMLElement *origin_xml = collision.FirstChildElement("origin"))
        {
            auto origin = parseOrigin(*origin_xml);
            if (!origin)
            {
                spdlog::error("parseCollision: <collision>/<origin> 解析失败（第 {} 行）", origin_xml->GetLineNum());
                return std::nullopt;
            }
            res.origin = std::move(*origin);
        }

        const XMLElement *geometry_xml = collision.FirstChildElement("geometry");
        if (!geometry_xml)
        {
            spdlog::error("parseCollision: <collision> 缺少 <geometry>（第 {} 行）", collision.GetLineNum());
            return std::nullopt;
        }

        auto geometry = parseGeometry(*geometry_xml);
        if (!geometry)
        {
            spdlog::error("parseCollision: <collision>/<geometry> 解析失败（第 {} 行）", geometry_xml->GetLineNum());
            return std::nullopt;
        }
        res.geometry = std::move(*geometry);

        return res;
    }

    std::optional<Material> RobotModel::parseMaterial(const XMLElement &material)
    {
        auto name = requiredAttr(material, "name");
        if (!name)
        {
            spdlog::error("parseMaterial: <material> 缺少 name 属性（第 {} 行）", material.GetLineNum());
            return std::nullopt;
        }

        Material res;
        res.name = std::move(*name);

        if (const XMLElement *color_xml = material.FirstChildElement("color"))
        {
            auto color = parseColor(*color_xml);
            if (!color)
            {
                spdlog::error("parseMaterial: <material>/<color> 解析失败（第 {} 行）", color_xml->GetLineNum());
                return std::nullopt;
            }
            res.color = *color;
        }

        return res;
    }

    std::optional<Color> RobotModel::parseColor(const XMLElement &color)
    {
        auto rgba = parseVec4(color.Attribute("rgba"));
        if (!rgba)
        {
            spdlog::error("parseColor: <color> 缺少 rgba 或格式无效（第 {} 行）", color.GetLineNum());
            return std::nullopt;
        }

        for (int i = 0; i < 4; ++i)
        {
            if (!std::isfinite((*rgba)[i]) || (*rgba)[i] < 0.0f || (*rgba)[i] > 1.0f)
            {
                spdlog::error("parseColor: <color> 的 rgba 分量必须在 [0,1] 内（第 {} 行）", color.GetLineNum());
                return std::nullopt;
            }
        }

        Color res;
        res.rgba = *rgba;
        return res;
    }

    bool RobotModel::initByURDF(const std::filesystem::path &path)
    {
        std::ifstream ifs(path, std::ios::binary);
        if (!ifs)
        {
            spdlog::error("initByURDF: 无法打开文件 '{}'", path.string());
            return false;
        }

        std::ostringstream oss;
        oss << ifs.rdbuf();
        const std::string xml = oss.str();

        XMLDocument doc;
        if (doc.Parse(xml.c_str(), xml.size()) != XML_SUCCESS)
        {
            spdlog::error("initByURDF: XML 解析失败（第 {} 行）：{}", doc.ErrorLineNum(), doc.ErrorStr());
            return false;
        }

        const XMLElement *robot = doc.RootElement();
        if (!robot || std::string(robot->Name()) != "robot")
        {
            spdlog::error("initByURDF: 根节点必须是 <robot>");
            return false;
        }

        std::string name;
        if (auto robot_name = requiredAttr(*robot, "name"))
            name = std::move(*robot_name);
        else
            spdlog::warn("initByURDF: <robot> 缺少 name 属性（第 {} 行）", robot->GetLineNum());

        std::map<std::string, Link> links;
        for (const XMLElement *link_xml = robot->FirstChildElement("link");
             link_xml;
             link_xml = link_xml->NextSiblingElement("link"))
        {
            auto link = parseLink(*link_xml);
            if (!link)
            {
                spdlog::error("initByURDF: <link> 解析失败（第 {} 行）", link_xml->GetLineNum());
                return false;
            }

            const std::string link_name = link->name;
            [[maybe_unused]] auto [it, inserted] = links.emplace(link_name, std::move(*link));
            if (!inserted)
            {
                spdlog::error("initByURDF: link '{}' 重名（第 {} 行）", link_name, link_xml->GetLineNum());
                return false;
            }
        }

        if (links.empty())
        {
            spdlog::error("initByURDF: 没有找到任何 <link>");
            return false;
        }

        std::map<std::string, Joint> joints;
        for (const XMLElement *joint_xml = robot->FirstChildElement("joint");
             joint_xml;
             joint_xml = joint_xml->NextSiblingElement("joint"))
        {
            auto joint = parseJoint(*joint_xml);
            if (!joint)
            {
                spdlog::error("initByURDF: <joint> 解析失败（第 {} 行）", joint_xml->GetLineNum());
                return false;
            }

            const std::string joint_name = joint->name;
            [[maybe_unused]] auto [it, inserted] = joints.emplace(joint_name, std::move(*joint));
            if (!inserted)
            {
                spdlog::error("initByURDF: joint '{}' 重名（第 {} 行）", joint_name, joint_xml->GetLineNum());
                return false;
            }
        }

        std::map<std::string, std::string> parent_of;
        for (const auto &[joint_name, joint] : joints)
        {
            auto parent = links.find(joint.parent_link);
            if (parent == links.end())
            {
                spdlog::error("initByURDF: joint '{}' 的 parent link '{}' 不存在", joint_name, joint.parent_link);
                return false;
            }

            auto child = links.find(joint.child_link);
            if (child == links.end())
            {
                spdlog::error("initByURDF: joint '{}' 的 child link '{}' 不存在", joint_name, joint.child_link);
                return false;
            }

            if (joint.parent_link == joint.child_link)
            {
                spdlog::error("initByURDF: joint '{}' 的 parent 与 child 相同", joint_name);
                return false;
            }

            [[maybe_unused]] auto [parent_it, first_parent] =
                parent_of.emplace(joint.child_link, joint.parent_link);
            if (!first_parent)
            {
                spdlog::error("initByURDF: link '{}' 有多个父 joint", joint.child_link);
                return false;
            }

            parent->second.child_joint_names.push_back(joint_name);
        }

        std::vector<std::string> roots;
        for (const auto &[link_name, link] : links)
        {
            if (!parent_of.contains(link_name))
                roots.push_back(link_name);
        }

        if (roots.size() != 1)
        {
            spdlog::error("initByURDF: 需要恰好一个根 link，实际找到 {} 个", roots.size());
            return false;
        }

        std::set<std::string> visited;
        std::vector<std::string> stack{roots.front()};
        while (!stack.empty())
        {
            std::string current = std::move(stack.back());
            stack.pop_back();

            if (!visited.insert(current).second)
            {
                spdlog::error("initByURDF: link '{}' 被重复访问，结构存在环", current);
                return false;
            }

            for (const std::string &joint_name : links.at(current).child_joint_names)
                stack.push_back(joints.at(joint_name).child_link);
        }

        if (visited.size() != links.size())
        {
            spdlog::error("initByURDF: 从根 link 出发无法访问全部 {} 个 link（存在环或断连）", links.size());
            return false;
        }

        links_ = std::move(links);
        joints_ = std::move(joints);
        root_link_name_ = std::move(roots.front());
        name_ = std::move(name);

        spdlog::info("initByURDF: robot '{}'，{} 个 link、{} 个 joint，根 link '{}'",
                     name_, links_.size(), joints_.size(), root_link_name_);
        return true;
    }

    const std::string &RobotModel::getName() const
    {
        return name_;
    }
    const Link *RobotModel::getRootLink() const
    {
        return getLink(this->root_link_name_);
    }
    const Link *RobotModel::getLink(const std::string &name) const
    {
        auto it = links_.find(name);
        return it != links_.end() ? &it->second : nullptr;
    }
    const Joint *RobotModel::getJoint(const std::string &name) const
    {
        auto it = joints_.find(name);
        return it != joints_.end() ? &it->second : nullptr;
    }
}
