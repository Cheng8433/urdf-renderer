#include "Log.h"
#include "parser/UrdfParser.h"
#include "validate/Validate.h"
#include "model/RobotModel.h"
#include "diagnostic/Diagnostic.h"

#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>
#include <spdlog/spdlog.h>

// 由 src/cli/CMakeLists.txt 注入；直接用编译器/IDE 编译时保留兜底值。
#ifndef URDF_RENDERER_VERSION
#define URDF_RENDERER_VERSION "unknown"
#endif
#ifndef URDF_RENDERER_BUILD_DATE
#define URDF_RENDERER_BUILD_DATE "unknown"
#endif

namespace
{
    enum class ExitCode
    {
        Success = 0,
        SomeValidateFalse = 1,
        UsageError = 3,
        OtherError = 4
    };

    namespace core = urdf_renderer::core;
    constexpr int to_int(ExitCode code) noexcept
    {
        return static_cast<int>(code);
    }

    void printHelp(){
        std::cout << "使用urdf-cli --help 查看使用说明\n";
    }
    void printHelpMessage()
    {
        std::cout << "用法:\n"
                     "  urdf-cli [--package-root <dir>]... <command> <file.urdf> [more.urdf ...]\n"
                     "\n"
                     "命令:\n"
                     "  --validate             校验 URDF：结构、引用、重名、数值；存在 Error 时退出码为 1\n"
                     "  --dump-tree            打印 link/joint 树结构（可一次给多个文件）\n"
                     "  --help                 显示本帮助\n"
                     "  --version              显示版本与构建日期\n"
                     "\n"
                     "选项:\n"
                     "  --package-root <dir>   追加 package:// 的搜索根目录，可重复\n"
                     "\n"
                     "示例:\n"
                     "  urdf-cli --validate robot.urdf\n"
                     "  urdf-cli --dump-tree robot.urdf arm.urdf\n"
                     "  urdf-cli --validate --package-root assets/robot robot.urdf\n"
                     "\n"
                     "退出码:\n"
                     "  0 成功    1 校验发现问题    3 用法错误    4 其他错误\n";
    }

    bool isValidPath(const std::filesystem::path &filepath)
    {
        std::error_code ec;
        const std::string display = filepath.string();
        if (!std::filesystem::exists(filepath, ec) && !ec)
        {
            std::cout << display << " 文件路径不存在\n";
            spdlog::warn("文件路径不存在: {}", display);
            return false;
        }
        if (ec)
        {
            std::cout << display << " 文件路径解析出错: " << ec.message() << "\n";
            spdlog::warn("文件路径解析出错: {} ({})", display, ec.message());
            return false;
        }
        return true;
    }

    std::string_view to_string(const core::Severity &s)
    {
        switch (s)
        {
        case core::Severity::Info:
            return "Info";
        case core::Severity::Warning:
            return "Warning";
        case core::Severity::Error:
            return "Error";
        }
        return "Unknown";
    }

    void printDiagnostics(const std::vector<core::Diagnostic> &diagnostics)
    {
        for (const auto &d : diagnostics)
        {
            std::cout << "  [" << to_string(d.severity) << "] " << d.code << " "
                      << d.element << ":" << d.line << " " << d.message << "\n";
        }
    }
    spdlog::level::level_enum toLogLevel(const core::Severity &severity)
    {
        switch (severity)
        {
        case core::Severity::Info:
            return spdlog::level::info;
        case core::Severity::Warning:
            return spdlog::level::warn;
        case core::Severity::Error:
            return spdlog::level::err;
        }
        return spdlog::level::info;
    }

    void logDiagnostics(const std::vector<core::Diagnostic> &diagnostics)
    {
        for (const auto &d : diagnostics)
        {
            spdlog::log(toLogLevel(d.severity), "severity:{},code:{},element:{},line:{},message:{}",
                        to_string(d.severity), d.code, d.element, d.line, d.message);
        }
    }

    void LogVersionMessage()
    {
        spdlog::info("urdf-cli version: {} build_date: {}", URDF_RENDERER_VERSION,
                     URDF_RENDERER_BUILD_DATE);
    }

    std::string_view jointTypeName(core::JointType type)
    {
        switch (type)
        {
        case core::JointType::Revolute:
            return "revolute";
        case core::JointType::Continuous:
            return "continuous";
        case core::JointType::Prismatic:
            return "prismatic";
        case core::JointType::Fixed:
            return "fixed";
        case core::JointType::Floating:
            return "floating";
        case core::JointType::Planar:
            return "planar";
        }
        return "unknown";
    }

    // 稳定、可 diff 的文本格式：每层缩进两个空格，字段顺序固定。
    void printLinkTree(const core::RobotModel &robot, const core::Link &link, int depth)
    {
        std::cout << std::string(static_cast<std::size_t>(depth) * 2, ' ') << "link " << link.name
                  << " [visuals=" << link.visuals.size() << " collisions=" << link.collisions.size()
                  << "]\n";

        for (const std::string &joint_name : robot.getChildJointNames(link.name))
        {
            const core::Joint *joint = robot.getJoint(joint_name);
            if (!joint)
                continue;

            std::cout << std::string(static_cast<std::size_t>(depth + 1) * 2, ' ') << "joint "
                      << joint->name << " type=" << jointTypeName(joint->type)
                      << " parent=" << joint->parent_link << " child=" << joint->child_link << "\n";

            if (const core::Link *child = robot.getLink(joint->child_link))
                printLinkTree(robot, *child, depth + 2);
        }
    }

    void printDumpTree(const core::RobotModel &robot)
    {
        std::cout << "robot: " << robot.name << " (links=" << robot.links.size()
                  << ", joints=" << robot.joints.size() << ")\n";
        std::cout << "root: " << robot.root_link << "\n";

        const core::Link *root = robot.getRootLink();
        if (!root)
        {
            std::cout << "(没有可打印的根 link)\n";
            return;
        }
        printLinkTree(robot, *root, 0);
    }
}

int main(int argc, char *argv[])
{
    bool validateFalseFlag = false;
    const unsigned int previous_cp = urdf_renderer::enableUtf8Console();
    urdf_renderer::initLogging();
    LogVersionMessage();
    // 统一收尾：确保日志落盘、控制台代码页还原后再退出。
    auto finish = [previous_cp](ExitCode code)
    {
        spdlog::default_logger()->flush();
        urdf_renderer::restoreConsoleCodePage(previous_cp);
        return to_int(code);
    };

    if (argc == 1)
    {
        std::cout << "urdf-cli 需要至少一个命令\n";
        printHelp();
        return finish(ExitCode::UsageError);
    }

    std::string_view command;
    bool has_command = false;
    std::vector<std::filesystem::path> files;
    std::vector<std::filesystem::path> package_roots;

    // 选项可出现在任意位置，文件路径与命令顺序无关。
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg(argv[i]);

        if (arg == "--package-root")
        {
            if (i + 1 >= argc)
            {
                std::cout << "--package-root 需要一个目录参数\n";
                printHelp();
                return finish(ExitCode::UsageError);
            }

            std::filesystem::path root(argv[++i]);
            std::error_code ec;
            if (!std::filesystem::is_directory(root, ec))
            {
                std::cout << "--package-root " << root.string() << " 不存在或不是目录";
                if (ec)
                    std::cout << "（" << ec.message() << "）";
                std::cout << "\n";
                printHelp();
                return finish(ExitCode::UsageError);
            }
            package_roots.emplace_back(std::move(root));
            continue;
        }

        if (arg == "--help" || arg == "--version" || arg == "--validate" || arg == "--dump-tree")
        {
            if (has_command && command != arg)
            {
                std::cout << "命令冲突：一次只能指定一个命令\n";
                printHelp();
                return finish(ExitCode::UsageError);
            }
            command = arg;
            has_command = true;
            continue;
        }

        if (arg.starts_with("--"))
        {
            std::cout << "未知选项: " << arg << "\n";
            printHelp();
            return finish(ExitCode::UsageError);
        }

        // 目录不能当 URDF 文件；出现说明多半是 --package-root 后面多写了一个目录。
        std::error_code ec;
        if (std::filesystem::is_directory(arg, ec))
        {
            std::cout << "参数 " << arg << " 是目录，不能作为 URDF 文件；"
                      << "目录请用 --package-root <dir> 指定（可重复）\n";
            printHelp();
            return finish(ExitCode::UsageError);
        }

        files.emplace_back(arg);
    }

    if (!has_command)
    {
        std::cout << "urdf-cli 需要一个命令\n";
        printHelp();
        return finish(ExitCode::UsageError);
    }
    
    // --help / --version 不需要文件参数。
    if (command == "--help")
    {
        printHelpMessage();
        return finish(ExitCode::Success);
    }
    if (command == "--version")
    {
        std::cout << "urdf-cli " << URDF_RENDERER_VERSION << " (build " << URDF_RENDERER_BUILD_DATE
                  << ")\n";
        return finish(ExitCode::Success);
    }
    if (files.empty())
    {
        std::cout << "urdf-cli 需要一个文件路径\n";
        printHelp();
        return finish(ExitCode::UsageError);
    }

    core::UrdfParser parser{core::ParseOptions{std::move(package_roots)}};

    if (command == "--validate")
    {
        for (const auto &file : files)
        {
            const std::string display = file.string();
            if (!isValidPath(file))
            {
                return finish(ExitCode::UsageError);
            }
            core::ParseResult res = parser.parseFile(file);
            if (!res.robot)
            {
                std::cout << "urdf文件: " << display << " 诊断发现问题\n";
                spdlog::error("urdf文件:{} 诊断发现问题", display);
                validateFalseFlag = true;
            }
            else
            {
                std::cout << "urdf文件: " << display << " 诊断未发现问题\n";
                spdlog::info("urdf文件:{} 诊断未发现问题", display);
            }
            printDiagnostics(res.diagnostics);
            logDiagnostics(res.diagnostics);
        }
    }
    else if (command == "--dump-tree")
    {
        for (const auto &file : files)
        {
            const std::string display = file.string();
            if (!isValidPath(file))
            {
                return finish(ExitCode::UsageError);
            }
            core::ParseResult res = parser.parseFile(file);
            if (!res.robot)
            {
                std::cout << "urdf文件: " << display << " 解析出错，无法打印dump-tree\n";
                spdlog::error("urdf文件:{} 解析有问题，无法打印dump-tree", display);
                validateFalseFlag = true;
                printDiagnostics(res.diagnostics);
                logDiagnostics(res.diagnostics);
            }
            else
            {
                std::cout << "urdf文件: " << display << " 解析未发现问题\n";
                spdlog::info("urdf文件:{} 解析未发现问题", display);
                printDumpTree(*res.robot);
            }
        }
    }

    if (validateFalseFlag)
    {
        return finish(ExitCode::SomeValidateFalse);
    }
    return finish(ExitCode::Success);
}
