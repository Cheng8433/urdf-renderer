#pragma once

#include "parser/ParseContext.h"

#include "tinyxml2.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace urdf_renderer::core::detail
{
    std::optional<std::string> requiredAttr(const tinyxml2::XMLElement &el, const char *key);
    std::string elementPath(const std::string &parent, const char *name);

    std::optional<double> parseDouble(std::string_view text);
    std::optional<glm::dvec3> parseVec3(std::string_view text);
    std::optional<glm::dvec4> parseVec4(std::string_view text);

    bool optionalDoubleAttr(const tinyxml2::XMLElement &el, const char *key, double &out);
    bool requiredDoubleAttr(const tinyxml2::XMLElement &el, const char *key, double &out);

    std::optional<JointType> jointTypeFromString(const std::string &value);

    std::filesystem::path resolveMeshPath(std::string_view filename, ParseContext &ctx, int line,
                                          const std::string &path);
}
