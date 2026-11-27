#include "parser/UrdfParser.h"
#include "parser/ElementParsers.h"
#include "parser/ParseContext.h"
#include "parser/XmlUtil.h"
#include "validate/Validate.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

// 解析器职责边界：只负责 XML → RobotModel 的解析，以及必须在解析期、
// 需要 XML 行号的报错（重复名、属性/数值非法等）。模型级不变式
// （引用、根、结构环、mimic 有效性）全部交给 validate()。
namespace urdf_renderer::core
{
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

        // 行号侧表：RobotModel 不存行号，这里沿节点走时记录，供 validate 报错回查。
        SourceLines source_lines;
        source_lines.robot = robot->GetLineNum();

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
            source_lines.links[link_name] = link_xml->GetLineNum();
            [[maybe_unused]] auto [it, inserted] = model.links.emplace(link_name, std::move(*link));
            if (!inserted)
            {
                ctx.error("URDF0006", "robot/link", link_xml->GetLineNum(), "link '" + link_name + "' 重名");
                return {std::nullopt, std::move(ctx.diagnostics)};
            }
        }

        // 没有 <link> 属于模型级完整性检查，交给 validate() 报 URDF1001。

        for (const tinyxml2::XMLElement *joint_xml = robot->FirstChildElement("joint");
             joint_xml;
             joint_xml = joint_xml->NextSiblingElement("joint"))
        {
            auto joint = detail::parseJoint(*joint_xml, ctx);
            if (!joint)
                return {std::nullopt, std::move(ctx.diagnostics)};

            const std::string joint_name = joint->name;
            source_lines.joints[joint_name] = joint_xml->GetLineNum();
            [[maybe_unused]] auto [it, inserted] = model.joints.emplace(joint_name, std::move(*joint));
            if (!inserted)
            {
                ctx.error("URDF0008", "robot/joint", joint_xml->GetLineNum(), "joint '" + joint_name + "' 重名");
                return {std::nullopt, std::move(ctx.diagnostics)};
            }
        }

        // 派生索引：joint 按 parent link 归组，供 validate 遍历与运动学使用。
        // 这里不做 parent 是否存在等判断——引用完整性由 validate() 负责。
        for (const auto &[joint_name, joint] : model.joints)
            model.child_joint_names[joint.parent_link].push_back(joint_name);

        const bool has_error = std::any_of(ctx.diagnostics.begin(), ctx.diagnostics.end(),
                                           [](const Diagnostic &diagnostic)
                                           { return diagnostic.severity == Severity::Error; });
        if (has_error)
            return {std::nullopt, std::move(ctx.diagnostics)};

        if (!validate(model, source_lines, ctx.diagnostics))
            return {std::nullopt, std::move(ctx.diagnostics)};

        return {std::move(model), std::move(ctx.diagnostics)};
    }
}
