#include "parser/UrdfParser.h"
#include "parser/ElementParsers.h"
#include "parser/ParseContext.h"
#include "parser/XmlUtil.h"
#include "validate/Validate.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

namespace urdf_renderer::core
{
    namespace
    {
        // 沿 mimic 链向上走，遇到重复节点即说明存在环（包括回到起点）
        bool mimicChainHasCycle(const RobotModel &model, const std::string &joint_name)
        {
            std::set<std::string> visited;
            std::string current = joint_name;

            while (true)
            {
                if (!visited.insert(current).second)
                    return true;

                const auto it = model.joints.find(current);
                if (it == model.joints.end() || !it->second.mimic)
                    return false;

                current = it->second.mimic->joint;
            }
        }
    }

    UrdfParser::UrdfParser(ParseOptions options) : options_(std::move(options))
    {
    }

    ParseResult UrdfParser::parseFile(const std::filesystem::path &path) const
    {
        std::ifstream ifs(path, std::ios::binary);
        if (!ifs)
            return {std::nullopt, {{Severity::Error, "URDF0001", path.string(), 0, "无法打开文件"}}};

        std::ostringstream oss;
        oss << ifs.rdbuf();
        return parseString(oss.str(), path.parent_path());
    }

    ParseResult UrdfParser::parseString(std::string_view xml, const std::filesystem::path &base_dir) const
    {
        detail::ParseContext ctx{options_, base_dir.empty() ? std::filesystem::current_path() : base_dir, {}};

        tinyxml2::XMLDocument doc;
        if (doc.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS)
        {
            ctx.error("URDF0002", "robot", doc.ErrorLineNum(), std::string("XML 解析失败：") + doc.ErrorStr());
            return {std::nullopt, std::move(ctx.diagnostics)};
        }

        const tinyxml2::XMLElement *robot = doc.RootElement();
        if (!robot || std::string(robot->Name()) != "robot")
        {
            ctx.error("URDF0003", "document", robot ? robot->GetLineNum() : 0, "根节点必须是 <robot>");
            return {std::nullopt, std::move(ctx.diagnostics)};
        }

        detail::reportUnknownChildren(ctx, *robot, "robot", {"link", "joint", "material", "gazebo", "transmission"});

        RobotModel model;
        if (auto robot_name = detail::requiredAttr(*robot, "name"))
            model.name = std::move(*robot_name);
        else
            ctx.warning("URDF0004", "robot", robot->GetLineNum(), "<robot> 缺少 name 属性");

        for (const tinyxml2::XMLElement *material_xml = robot->FirstChildElement("material");
             material_xml;
             material_xml = material_xml->NextSiblingElement("material"))
        {
            auto material = detail::parseMaterial(*material_xml, ctx, "robot/material");
            if (!material)
                return {std::nullopt, std::move(ctx.diagnostics)};

            const std::string material_name = material->name;
            [[maybe_unused]] auto [it, inserted] = model.materials.emplace(material_name, std::move(*material));
            if (!inserted)
            {
                ctx.error("URDF0005", "robot/material", material_xml->GetLineNum(),
                          "material '" + material_name + "' 重名");
                return {std::nullopt, std::move(ctx.diagnostics)};
            }
        }

        for (const tinyxml2::XMLElement *link_xml = robot->FirstChildElement("link");
             link_xml;
             link_xml = link_xml->NextSiblingElement("link"))
        {
            auto link = detail::parseLink(*link_xml, ctx, model.materials);
            if (!link)
                return {std::nullopt, std::move(ctx.diagnostics)};

            const std::string link_name = link->name;
            [[maybe_unused]] auto [it, inserted] = model.links.emplace(link_name, std::move(*link));
            if (!inserted)
            {
                ctx.error("URDF0006", "robot/link", link_xml->GetLineNum(), "link '" + link_name + "' 重名");
                return {std::nullopt, std::move(ctx.diagnostics)};
            }
        }

        if (model.links.empty())
        {
            ctx.error("URDF0007", "robot", robot->GetLineNum(), "没有找到任何 <link>");
            return {std::nullopt, std::move(ctx.diagnostics)};
        }

        for (const tinyxml2::XMLElement *joint_xml = robot->FirstChildElement("joint");
             joint_xml;
             joint_xml = joint_xml->NextSiblingElement("joint"))
        {
            auto joint = detail::parseJoint(*joint_xml, ctx);
            if (!joint)
                return {std::nullopt, std::move(ctx.diagnostics)};

            const std::string joint_name = joint->name;
            [[maybe_unused]] auto [it, inserted] = model.joints.emplace(joint_name, std::move(*joint));
            if (!inserted)
            {
                ctx.error("URDF0008", "robot/joint", joint_xml->GetLineNum(), "joint '" + joint_name + "' 重名");
                return {std::nullopt, std::move(ctx.diagnostics)};
            }
        }

        for (auto &[joint_name, joint] : model.joints)
        {
            if (joint.mimic && (joint.mimic->joint == joint_name || !model.joints.contains(joint.mimic->joint)))
            {
                ctx.warning("URDF2401", "robot/joint[@name=" + joint_name + "]", 0,
                            "mimic 目标 '" + joint.mimic->joint + "' 不存在或指向自身，已断开联动");
                joint.mimic.reset();
            }
            else if (joint.mimic && mimicChainHasCycle(model, joint_name))
            {
                ctx.warning("URDF2401", "robot/joint[@name=" + joint_name + "]", 0,
                            "mimic 链存在环，已断开联动");
                joint.mimic.reset();
            }

            if (model.links.contains(joint.parent_link))
                model.child_joint_names[joint.parent_link].push_back(joint_name);
        }

        std::set<std::string> child_links;
        for (const auto &[joint_name, joint] : model.joints)
            child_links.insert(joint.child_link);

        std::vector<std::string> roots;
        for (const auto &[link_name, link] : model.links)
        {
            if (!child_links.contains(link_name))
                roots.push_back(link_name);
        }

        if (roots.size() == 1)
            model.root_link = roots.front();

        const bool has_error = std::any_of(ctx.diagnostics.begin(), ctx.diagnostics.end(),
                                           [](const Diagnostic &diagnostic)
                                           { return diagnostic.severity == Severity::Error; });
        if (has_error)
            return {std::nullopt, std::move(ctx.diagnostics)};

        if (!validate(model, ctx.diagnostics))
            return {std::nullopt, std::move(ctx.diagnostics)};

        return {std::move(model), std::move(ctx.diagnostics)};
    }
}
