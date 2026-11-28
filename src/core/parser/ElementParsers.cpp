#include "parser/ElementParsers.h"
#include "parser/XmlUtil.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace urdf_renderer::core::detail
{
    using namespace tinyxml2;

    namespace
    {
        // <material> 的内容部分，不关心名字与引用语义
        struct MaterialBody
        {
            std::optional<Color> color;
            std::optional<Texture> texture;
        };
        std::optional<Origin> parseOrigin(const XMLElement &origin, ParseContext &ctx, const std::string &path)
        {
            Origin res;

            if (const char *xyz = origin.Attribute("xyz"))
            {
                auto value = parseVec3(xyz);
                if (!value || !std::isfinite(value->x) || !std::isfinite(value->y) || !std::isfinite(value->z))
                {
                    ctx.error("URDF1101", path, origin.GetLineNum(), "<origin> 的 xyz 无效");
                    return std::nullopt;
                }
                res.xyz = *value;
            }

            if (const char *rpy = origin.Attribute("rpy"))
            {
                auto value = parseVec3(rpy);
                if (!value || !std::isfinite(value->x) || !std::isfinite(value->y) || !std::isfinite(value->z))
                {
                    ctx.error("URDF1102", path, origin.GetLineNum(), "<origin> 的 rpy 无效");
                    return std::nullopt;
                }
                res.rpy = *value;
            }

            return res;
        }

        std::optional<Axis> parseAxis(const XMLElement &axis, ParseContext &ctx, const std::string &path)
        {
            Axis res;
            const char *xyz = axis.Attribute("xyz");
            if (!xyz)
                return res;

            auto value = parseVec3(xyz);
            if (!value || !std::isfinite(value->x) || !std::isfinite(value->y) || !std::isfinite(value->z))
            {
                ctx.error("URDF1201", path, axis.GetLineNum(), "<axis> 的 xyz 无效");
                return std::nullopt;
            }

            const double length = glm::length(*value);
            if (!std::isfinite(length))
            {
                ctx.error("URDF1201", path, axis.GetLineNum(), "<axis> 的 xyz 无效");
                return std::nullopt;
            }
            if (length == 0.0)
            {
                ctx.warning("URDF1202", path, axis.GetLineNum(), "<axis> 是零向量，回退为 (1, 0, 0)");
                return res;
            }

            res.xyz = *value / length;
            return res;
        }

        std::optional<JointLimits> parseJointLimit(const XMLElement &limit, ParseContext &ctx, const std::string &path)
        {
            JointLimits res;

            if (!optionalDoubleAttr(limit, "lower", res.lower) ||
                !optionalDoubleAttr(limit, "upper", res.upper) ||
                !optionalDoubleAttr(limit, "effort", res.effort) ||
                !optionalDoubleAttr(limit, "velocity", res.velocity) ||
                !std::isfinite(res.lower) || !std::isfinite(res.upper) ||
                !std::isfinite(res.effort) || !std::isfinite(res.velocity))
            {
                ctx.error("URDF1301", path, limit.GetLineNum(), "<limit> 存在无效数值");
                return std::nullopt;
            }

            if (res.lower > res.upper)
                ctx.warning("URDF1302", path, limit.GetLineNum(), "<limit> 的 lower 大于 upper");

            return res;
        }

        std::optional<Mimic> parseMimic(const XMLElement &mimic, ParseContext &ctx, const std::string &path)
        {
            auto target = requiredAttr(mimic, "joint");
            if (!target)
            {
                ctx.error("URDF1401", path, mimic.GetLineNum(), "<mimic> 缺少 joint 属性");
                return std::nullopt;
            }

            Mimic res;
            res.joint = std::move(*target);

            if (!optionalDoubleAttr(mimic, "multiplier", res.multiplier) ||
                !optionalDoubleAttr(mimic, "offset", res.offset))
            {
                ctx.error("URDF1402", path, mimic.GetLineNum(), "<mimic> 的 multiplier/offset 无效");
                return std::nullopt;
            }

            return res;
        }

        std::optional<Color> parseColor(const XMLElement &color, ParseContext &ctx, const std::string &path)
        {
            const char *rgba_text = color.Attribute("rgba");
            auto rgba = parseVec4(rgba_text ? rgba_text : "");
            if (!rgba)
            {
                ctx.error("URDF1501", path, color.GetLineNum(), "<color> 缺少 rgba 或格式无效");
                return std::nullopt;
            }

            for (int i = 0; i < 4; ++i)
            {
                if (!std::isfinite((*rgba)[i]) || (*rgba)[i] < 0.0 || (*rgba)[i] > 1.0)
                {
                    ctx.error("URDF1502", path, color.GetLineNum(), "<color> 的 rgba 分量必须在 [0,1] 内");
                    return std::nullopt;
                }
            }

            Color res;
            res.rgba = *rgba;
            return res;
        }

        std::optional<Texture> parseTexture(const XMLElement &texture, ParseContext &ctx, const std::string &path)
        {
            auto filename = requiredAttr(texture, "filename");
            if (!filename)
            {
                ctx.error("URDF1603", path, texture.GetLineNum(), "<texture> 缺少 filename 属性");
                return std::nullopt;
            }

            Texture res;
            res.fileName = std::move(*filename);
            // 与 <mesh> 共用同一套路径规则（package://、file://、相对 base_dir）
            res.path = resolveMeshPath(res.fileName, ctx, texture.GetLineNum(), path);
            return res;
        }

        std::optional<MaterialBody> parseMaterialBody(const XMLElement &material, ParseContext &ctx,
                                                      const std::string &path)
        {
            MaterialBody body;

            if (const XMLElement *color_xml = material.FirstChildElement("color"))
            {
                auto color = parseColor(*color_xml, ctx, elementPath(path, "color"));
                if (!color)
                    return std::nullopt;
                body.color = *color;
            }

            if (const XMLElement *texture_xml = material.FirstChildElement("texture"))
            {
                auto texture = parseTexture(*texture_xml, ctx, elementPath(path, "texture"));
                if (!texture)
                    return std::nullopt;
                body.texture = std::move(*texture);
            }

            return body;
        }

        Material makeMaterial(std::string name, MaterialBody body)
        {
            Material m;
            m.name = std::move(name);
            if (body.color)
                m.color = *body.color;
            if (body.texture)
                m.texture = std::move(body.texture);
            return m;
        }

        std::optional<Geometry> parseGeometry(const XMLElement &geometry, ParseContext &ctx, const std::string &path)
        {
            const XMLElement *shape = geometry.FirstChildElement();
            if (!shape)
            {
                ctx.error("URDF1701", path, geometry.GetLineNum(), "<geometry> 缺少形状元素");
                return std::nullopt;
            }

            const std::string type = shape->Name();
            Geometry res;

            if (type == "box")
            {
                auto size_text = requiredAttr(*shape, "size");
                auto size = size_text ? parseVec3(*size_text) : std::nullopt;
                if (!size || !std::isfinite(size->x) || !std::isfinite(size->y) || !std::isfinite(size->z) ||
                    size->x <= 0.0 || size->y <= 0.0 || size->z <= 0.0)
                {
                    ctx.error("URDF1702", path, shape->GetLineNum(), "<box> 的 size 无效");
                    return std::nullopt;
                }
                res.shape = BoxGeometry{*size};
            }
            else if (type == "sphere")
            {
                auto radius_text = requiredAttr(*shape, "radius");
                auto radius = radius_text ? parseDouble(*radius_text) : std::nullopt;
                if (!radius || !std::isfinite(*radius) || *radius <= 0.0)
                {
                    ctx.error("URDF1703", path, shape->GetLineNum(), "<sphere> 的 radius 无效");
                    return std::nullopt;
                }
                res.shape = SphereGeometry{*radius};
            }
            else if (type == "cylinder")
            {
                auto radius_text = requiredAttr(*shape, "radius");
                auto length_text = requiredAttr(*shape, "length");
                auto radius = radius_text ? parseDouble(*radius_text) : std::nullopt;
                auto length = length_text ? parseDouble(*length_text) : std::nullopt;
                if (!radius || !length || !std::isfinite(*radius) || !std::isfinite(*length) ||
                    *radius <= 0.0 || *length <= 0.0)
                {
                    ctx.error("URDF1704", path, shape->GetLineNum(), "<cylinder> 的 radius/length 无效");
                    return std::nullopt;
                }
                res.shape = CylinderGeometry{*radius, *length};
            }
            else if (type == "mesh")
            {
                auto filename = requiredAttr(*shape, "filename");
                if (!filename)
                {
                    ctx.error("URDF1705", path, shape->GetLineNum(), "<mesh> 缺少 filename 属性");
                    return std::nullopt;
                }

                MeshGeometry mesh;
                mesh.filename = std::move(*filename);
                mesh.resolved = resolveMeshPath(mesh.filename, ctx, shape->GetLineNum(), path);

                if (const char *scale_text = shape->Attribute("scale"))
                {
                    auto scale = parseVec3(scale_text);
                    if (!scale || !std::isfinite(scale->x) || !std::isfinite(scale->y) ||
                        !std::isfinite(scale->z) || scale->x <= 0.0 || scale->y <= 0.0 || scale->z <= 0.0)
                    {
                        ctx.error("URDF1706", path, shape->GetLineNum(), "<mesh> 的 scale 无效");
                        return std::nullopt;
                    }
                    mesh.scale = *scale;
                }

                res.shape = std::move(mesh);
            }
            else
            {
                ctx.error("URDF1707", path, shape->GetLineNum(), "未知的形状类型 '" + type + "'");
                return std::nullopt;
            }

            return res;
        }

        std::optional<Inertial> parseInertial(const XMLElement &inertial, ParseContext &ctx, const std::string &path)
        {
            reportUnknownChildren(ctx, inertial, path, {"origin", "mass", "inertia"});

            Inertial res;

            if (const XMLElement *origin_xml = inertial.FirstChildElement("origin"))
            {
                auto origin = parseOrigin(*origin_xml, ctx, elementPath(path, "origin"));
                if (!origin)
                    return std::nullopt;
                res.origin = *origin;
            }

            const XMLElement *mass_xml = inertial.FirstChildElement("mass");
            if (!mass_xml)
            {
                ctx.error("URDF1801", path, inertial.GetLineNum(), "<inertial> 缺少 <mass>");
                return std::nullopt;
            }

            auto mass = requiredAttr(*mass_xml, "value");
            auto mass_value = mass ? parseDouble(*mass) : std::nullopt;
            if (!mass_value || !std::isfinite(*mass_value) || *mass_value < 0.0)
            {
                ctx.error("URDF1802", path, mass_xml->GetLineNum(), "<mass> 的 value 无效");
                return std::nullopt;
            }
            res.mass = *mass_value;

            const XMLElement *inertia_xml = inertial.FirstChildElement("inertia");
            if (!inertia_xml)
            {
                ctx.error("URDF1803", path, inertial.GetLineNum(), "<inertial> 缺少 <inertia>");
                return std::nullopt;
            }

            double ixx{}, ixy{}, ixz{}, iyy{}, iyz{}, izz{};
            if (!requiredDoubleAttr(*inertia_xml, "ixx", ixx) ||
                !requiredDoubleAttr(*inertia_xml, "ixy", ixy) ||
                !requiredDoubleAttr(*inertia_xml, "ixz", ixz) ||
                !requiredDoubleAttr(*inertia_xml, "iyy", iyy) ||
                !requiredDoubleAttr(*inertia_xml, "iyz", iyz) ||
                !requiredDoubleAttr(*inertia_xml, "izz", izz))
            {
                ctx.error("URDF1804", path, inertia_xml->GetLineNum(), "<inertia> 缺少必要的惯性张量属性");
                return std::nullopt;
            }

            res.inertia = glm::dmat3(
                ixx, ixy, ixz,
                ixy, iyy, iyz,
                ixz, iyz, izz);

            return res;
        }

        std::optional<Material> resolveMaterial(const XMLElement &material, ParseContext &ctx,
                                                const std::string &path,
                                                std::map<std::string, Material> &robot_materials)
        {
            auto name = requiredAttr(material, "name");
            if (!name)
            {
                ctx.error("URDF1901", path, material.GetLineNum(), "<material> 缺少 name 属性");
                return std::nullopt;
            }
            // 已有同名定义：整份复用（含 texture），先定义者生效，内联内容被忽略
            if (const auto it = robot_materials.find(*name); it != robot_materials.end())
                return it->second;

            auto body = parseMaterialBody(material, ctx, path);
            if (!body)
                return std::nullopt;

            if (body->color || body->texture)
                return robot_materials.emplace(*name, makeMaterial(*name, *body)).first->second;
            ctx.warning("URDF1902", path, material.GetLineNum(),
                        "material '" + *name + "' 未定义，使用默认颜色");
            return makeMaterial(std::move(*name), {});
        }

        std::optional<Visual> parseVisual(const XMLElement &visual, ParseContext &ctx, const std::string &path,
                                          std::map<std::string, Material> &robot_materials)
        {
            reportUnknownChildren(ctx, visual, path, {"origin", "geometry", "material"});

            Visual res;

            if (const char *name = visual.Attribute("name"))
                res.name = name;

            if (const XMLElement *origin_xml = visual.FirstChildElement("origin"))
            {
                auto origin = parseOrigin(*origin_xml, ctx, elementPath(path, "origin"));
                if (!origin)
                    return std::nullopt;
                res.origin = *origin;
            }

            const XMLElement *geometry_xml = visual.FirstChildElement("geometry");
            if (!geometry_xml)
            {
                ctx.error("URDF2001", path, visual.GetLineNum(), "<visual> 缺少 <geometry>");
                return std::nullopt;
            }

            auto geometry = parseGeometry(*geometry_xml, ctx, elementPath(path, "geometry"));
            if (!geometry)
                return std::nullopt;
            res.geometry = std::move(*geometry);

            if (const XMLElement *material_xml = visual.FirstChildElement("material"))
            {
                auto material =
                    resolveMaterial(*material_xml, ctx, elementPath(path, "material"), robot_materials);
                if (!material)
                    return std::nullopt;
                res.material = std::move(*material);
            }

            return res;
        }

        std::optional<Collision> parseCollision(const XMLElement &collision, ParseContext &ctx, const std::string &path)
        {
            reportUnknownChildren(ctx, collision, path, {"origin", "geometry"});

            Collision res;

            if (const char *name = collision.Attribute("name"))
                res.name = name;

            if (const XMLElement *origin_xml = collision.FirstChildElement("origin"))
            {
                auto origin = parseOrigin(*origin_xml, ctx, elementPath(path, "origin"));
                if (!origin)
                    return std::nullopt;
                res.origin = *origin;
            }

            const XMLElement *geometry_xml = collision.FirstChildElement("geometry");
            if (!geometry_xml)
            {
                ctx.error("URDF2101", path, collision.GetLineNum(), "<collision> 缺少 <geometry>");
                return std::nullopt;
            }

            auto geometry = parseGeometry(*geometry_xml, ctx, elementPath(path, "geometry"));
            if (!geometry)
                return std::nullopt;
            res.geometry = std::move(*geometry);

            return res;
        }
    }
    std::optional<Material> parseMaterial(const XMLElement &material, ParseContext &ctx, const std::string &path)
    {
        reportUnknownChildren(ctx, material, path, {"color", "texture"});

        auto name = requiredAttr(material, "name");
        if (!name)
        {
            ctx.error("URDF1601", path, material.GetLineNum(), "<material> 缺少 name 属性");
            return std::nullopt;
        }

        auto body = parseMaterialBody(material, ctx, path);
        if (!body)
            return std::nullopt;
        return makeMaterial(std::move(*name), std::move(*body));
    }

    std::optional<Link> parseLink(const XMLElement &link, ParseContext &ctx,
                                  std::map<std::string, Material> &robot_materials)
    {
        auto name = requiredAttr(link, "name");
        if (!name)
        {
            ctx.error("URDF2201", "robot/link", link.GetLineNum(), "<link> 缺少 name 属性");
            return std::nullopt;
        }

        Link res;
        res.name = std::move(*name);
        const std::string path = "robot/link[@name=" + res.name + "]";

        reportUnknownChildren(ctx, link, path, {"inertial", "visual", "collision"});

        if (const XMLElement *inertial_xml = link.FirstChildElement("inertial"))
        {
            auto inertial = parseInertial(*inertial_xml, ctx, elementPath(path, "inertial"));
            if (!inertial)
                return std::nullopt;
            res.inertial = std::move(*inertial);
        }

        for (const XMLElement *visual_xml = link.FirstChildElement("visual");
             visual_xml;
             visual_xml = visual_xml->NextSiblingElement("visual"))
        {
            auto visual = parseVisual(*visual_xml, ctx, elementPath(path, "visual"), robot_materials);
            if (!visual)
                return std::nullopt;
            res.visuals.push_back(std::move(*visual));
        }

        for (const XMLElement *collision_xml = link.FirstChildElement("collision");
             collision_xml;
             collision_xml = collision_xml->NextSiblingElement("collision"))
        {
            auto collision = parseCollision(*collision_xml, ctx, elementPath(path, "collision"));
            if (!collision)
                return std::nullopt;
            res.collisions.push_back(std::move(*collision));
        }

        return res;
    }

    std::optional<Joint> parseJoint(const XMLElement &joint, ParseContext &ctx)
    {
        auto name = requiredAttr(joint, "name");
        if (!name)
        {
            ctx.error("URDF2301", "robot/joint", joint.GetLineNum(), "<joint> 缺少 name 属性");
            return std::nullopt;
        }

        Joint res;
        res.name = std::move(*name);
        const std::string path = "robot/joint[@name=" + res.name + "]";

        reportUnknownChildren(ctx, joint, path,
                              {"parent", "child", "origin", "axis", "limit", "mimic", "dynamics", "calibration",
                               "safety_controller"});

        auto joint_type = requiredAttr(joint, "type");
        if (!joint_type)
        {
            ctx.error("URDF2302", path, joint.GetLineNum(), "<joint> 缺少 type 属性");
            return std::nullopt;
        }

        auto type = jointTypeFromString(*joint_type);
        if (!type)
        {
            ctx.error("URDF2303", path, joint.GetLineNum(), "无效的 joint type '" + *joint_type + "'");
            return std::nullopt;
        }

        res.type = *type;
        if (res.type == JointType::Floating || res.type == JointType::Planar)
        {
            ctx.warning("URDF2304", path, joint.GetLineNum(),
                        "joint type '" + *joint_type + "' 暂不支持，按 fixed 处理");
            res.type = JointType::Fixed;
        }

        const XMLElement *parent_xml = joint.FirstChildElement("parent");
        if (!parent_xml)
        {
            ctx.error("URDF2305", path, joint.GetLineNum(), "<joint> 缺少 <parent>");
            return std::nullopt;
        }
        auto parent = requiredAttr(*parent_xml, "link");
        if (!parent)
        {
            ctx.error("URDF2306", path, parent_xml->GetLineNum(), "<parent> 缺少 link 属性");
            return std::nullopt;
        }
        res.parent_link = std::move(*parent);

        const XMLElement *child_xml = joint.FirstChildElement("child");
        if (!child_xml)
        {
            ctx.error("URDF2307", path, joint.GetLineNum(), "<joint> 缺少 <child>");
            return std::nullopt;
        }
        auto child = requiredAttr(*child_xml, "link");
        if (!child)
        {
            ctx.error("URDF2308", path, child_xml->GetLineNum(), "<child> 缺少 link 属性");
            return std::nullopt;
        }
        res.child_link = std::move(*child);

        if (const XMLElement *origin_xml = joint.FirstChildElement("origin"))
        {
            auto origin = parseOrigin(*origin_xml, ctx, elementPath(path, "origin"));
            if (!origin)
                return std::nullopt;
            res.origin = *origin;
        }

        if (const XMLElement *axis_xml = joint.FirstChildElement("axis"))
        {
            auto axis = parseAxis(*axis_xml, ctx, elementPath(path, "axis"));
            if (!axis)
                return std::nullopt;
            res.axis = *axis;
        }

        if (const XMLElement *limit_xml = joint.FirstChildElement("limit"))
        {
            auto limit = parseJointLimit(*limit_xml, ctx, elementPath(path, "limit"));
            if (!limit)
                return std::nullopt;
            res.limit = *limit;
        }
        else if (res.type == JointType::Revolute || res.type == JointType::Prismatic)
        {
            ctx.error("URDF2309", path, joint.GetLineNum(), "revolute/prismatic 关节缺少 <limit>");
            return std::nullopt;
        }

        if (const XMLElement *mimic_xml = joint.FirstChildElement("mimic"))
        {
            auto mimic = parseMimic(*mimic_xml, ctx, elementPath(path, "mimic"));
            if (!mimic)
                return std::nullopt;
            res.mimic = std::move(*mimic);
        }

        return res;
    }

    void reportUnknownChildren(ParseContext &ctx, const XMLElement &parent, const std::string &path,
                               std::initializer_list<const char *> known)
    {
        for (const XMLElement *child = parent.FirstChildElement(); child; child = child->NextSiblingElement())
        {
            const std::string name = child->Name();
            const bool is_known = std::any_of(known.begin(), known.end(),
                                              [&name](const char *item)
                                              { return name == item; });
            if (!is_known)
                ctx.info("URDF9001", path, child->GetLineNum(), "忽略未知元素 <" + name + ">");
        }
    }
}
