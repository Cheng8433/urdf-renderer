#pragma once

#include "model/RobotModel.h"
#include "parser/ParseContext.h"

#include "tinyxml2.h"

#include <initializer_list>
#include <map>
#include <optional>
#include <string>

namespace urdf_renderer::core::detail
{
    std::optional<Material> parseMaterial(const tinyxml2::XMLElement &material, ParseContext &ctx,
                                          const std::string &path);
    std::optional<Link> parseLink(const tinyxml2::XMLElement &link, ParseContext &ctx,
                                  const std::map<std::string, Material> &robot_materials);
    std::optional<Joint> parseJoint(const tinyxml2::XMLElement &joint, ParseContext &ctx);

    void reportUnknownChildren(ParseContext &ctx, const tinyxml2::XMLElement &parent, const std::string &path,
                               std::initializer_list<const char *> known);
}
