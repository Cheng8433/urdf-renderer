#pragma once

#include "diagnostic/Diagnostic.h"
#include "model/RobotModel.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace urdf_renderer::core
{
    struct ParseOptions
    {
        std::vector<std::filesystem::path> package_roots;
    };

    struct ParseResult
    {
        std::optional<RobotModel> robot;
        std::vector<Diagnostic> diagnostics;

        bool ok() const { return robot.has_value(); }
    };

    class UrdfParser
    {
    public:
        explicit UrdfParser(ParseOptions options = {});

        ParseResult parseFile(const std::filesystem::path &path) const;
        ParseResult parseString(std::string_view xml, const std::filesystem::path &base_dir = {}) const;

    private:
        ParseOptions options_;
    };
}
