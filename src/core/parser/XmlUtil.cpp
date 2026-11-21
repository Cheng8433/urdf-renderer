#include "parser/XmlUtil.h"

#include <array>
#include <cctype>
#include <charconv>

namespace urdf_renderer::core::detail
{
    namespace
    {
        // 将 N 个以空白分隔的浮点数解析到定长数组；数量必须恰好为 N，且不允许多余字符。
        template <std::size_t N>
        std::optional<std::array<double, N>> parseNumbers(std::string_view text)
        {
            if (text.empty())
                return std::nullopt;

            std::array<double, N> values{};
            const char *first = text.data();
            const char *last = first + text.size();

            for (std::size_t i = 0; i < N; ++i)
            {
                while (first != last && std::isspace(static_cast<unsigned char>(*first)))
                    ++first;
                if (first == last)
                    return std::nullopt;

                // xs:double 允许显式正号（如 "+3"），std::from_chars 不接受，先跳过。
                if (*first == '+')
                    ++first;

                double value{};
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
    }

    std::optional<std::string> requiredAttr(const tinyxml2::XMLElement &el, const char *key)
    {
        const char *value = el.Attribute(key);
        if (!value || *value == '\0')
            return std::nullopt;
        return std::string(value);
    }

    std::string elementPath(const std::string &parent, const char *name)
    {
        return parent.empty() ? std::string(name) : parent + "/" + name;
    }

    std::optional<double> parseDouble(std::string_view text)
    {
        auto values = parseNumbers<1>(text);
        if (!values)
            return std::nullopt;
        return (*values)[0];
    }

    std::optional<glm::dvec3> parseVec3(std::string_view text)
    {
        auto values = parseNumbers<3>(text);
        if (!values)
            return std::nullopt;
        return glm::dvec3((*values)[0], (*values)[1], (*values)[2]);
    }

    std::optional<glm::dvec4> parseVec4(std::string_view text)
    {
        auto values = parseNumbers<4>(text);
        if (!values)
            return std::nullopt;
        return glm::dvec4((*values)[0], (*values)[1], (*values)[2], (*values)[3]);
    }

    bool optionalDoubleAttr(const tinyxml2::XMLElement &el, const char *key, double &out)
    {
        const char *text = el.Attribute(key);
        if (!text)
            return true;

        auto value = parseDouble(text);
        if (!value)
            return false;

        out = *value;
        return true;
    }

    bool requiredDoubleAttr(const tinyxml2::XMLElement &el, const char *key, double &out)
    {
        const char *text = el.Attribute(key);
        if (!text)
            return false;

        auto value = parseDouble(text);
        if (!value)
            return false;

        out = *value;
        return true;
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

    std::filesystem::path resolveMeshPath(std::string_view filename, ParseContext &ctx, int line,
                                          const std::string &path)
    {
        namespace fs = std::filesystem;

        if (filename.starts_with("package://"))
        {
            std::string_view rest = filename.substr(10);
            const auto slash = rest.find('/');
            if (slash == std::string_view::npos)
            {
                ctx.warning("URDF3003", path, line, "package:// 路径缺少包内相对路径");
                return {};
            }

            const std::string package(rest.substr(0, slash));
            const std::string relative(rest.substr(slash + 1));

            for (const auto &root : ctx.options.package_roots)
            {
                const fs::path candidate = (root / package / relative).lexically_normal();
                if (fs::exists(candidate))
                    return candidate;
            }

            ctx.warning("URDF3001", path, line,
                        "package://" + package + "/" + relative + " 未在 package_root 中找到");
            return {};
        }

        std::string plain(filename);
        if (plain.starts_with("file://"))
            plain.erase(0, 7);

        if (plain.size() >= 3 && plain[0] == '/' && std::isalpha(static_cast<unsigned char>(plain[1])) &&
            plain[2] == ':')
            plain.erase(0, 1);

        fs::path result(plain);
        if (result.is_relative())
            result = ctx.base_dir / result;
        result = result.lexically_normal();

        if (!fs::exists(result))
            ctx.warning("URDF3002", path, line, "mesh 文件不存在：" + result.string());

        return result;
    }
}
