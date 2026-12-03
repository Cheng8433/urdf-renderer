#include "cli.h"

#include "DiagnosticLog.h"
#include "Log.h"
#include "diagnostic/Diagnostic.h"
#include "model/RobotModel.h"
#include "parser/UrdfParser.h"

#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace urdf_renderer::cli
{
    namespace
    {
        namespace core = urdf_renderer::core;

        void printHelpHint()
        {
            std::cout << "使用urdfc --help 查看使用说明\n";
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

        void printDiagnostics(const std::vector<core::Diagnostic> &diagnostics)
        {
            for (const auto &d : diagnostics)
            {
                std::cout << "  [" << core::severityDisplayName(d.severity) << "] " << d.code
                          << " " << d.element << ":" << d.line << " " << d.message << "\n";
            }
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
            std::cout << std::string(static_cast<std::size_t>(depth) * 2, ' ') << "link "
                      << link.name << " [visuals=" << link.visuals.size()
                      << " collisions=" << link.collisions.size() << "]\n";

            for (const std::string &joint_name : robot.getChildJointNames(link.name))
            {
                const core::Joint *joint = robot.getJoint(joint_name);
                if (!joint)
                    continue;

                std::cout << std::string(static_cast<std::size_t>(depth + 1) * 2, ' ') << "joint "
                          << joint->name << " type=" << jointTypeName(joint->type)
                          << " parent=" << joint->parent_link
                          << " child=" << joint->child_link << "\n";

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

        RunStatus runValidate(const Options &options, core::UrdfParser &parser)
        {
            RunStatus status = RunStatus::Success;
            for (const auto &file : options.files)
            {
                const std::string display = file.string();
                if (!isValidPath(file))
                    return RunStatus::InvalidInput;

                const core::ParseResult res = parser.parseFile(file);
                if (!res.robot)
                {
                    std::cout << "urdf文件: " << display << " 诊断发现问题\n";
                    spdlog::error("urdf文件:{} 诊断发现问题", display);
                    status = RunStatus::ProblemsFound;
                }
                else
                {
                    std::cout << "urdf文件: " << display << " 诊断未发现问题\n";
                    spdlog::info("urdf文件:{} 诊断未发现问题", display);
                }
                printDiagnostics(res.diagnostics);
                urdf_renderer::logDiagnostics(res.diagnostics);
            }
            return status;
        }

        RunStatus runDumpTree(const Options &options, core::UrdfParser &parser)
        {
            RunStatus status = RunStatus::Success;
            for (const auto &file : options.files)
            {
                const std::string display = file.string();
                if (!isValidPath(file))
                    return RunStatus::InvalidInput;

                const core::ParseResult res = parser.parseFile(file);
                if (!res.robot)
                {
                    std::cout << "urdf文件: " << display << " 解析出错，无法打印dump-tree\n";
                    spdlog::error("urdf文件:{} 解析有问题，无法打印dump-tree", display);
                    status = RunStatus::ProblemsFound;
                    printDiagnostics(res.diagnostics);
                    urdf_renderer::logDiagnostics(res.diagnostics);
                }
                else
                {
                    std::cout << "urdf文件: " << display << " 解析未发现问题\n";
                    spdlog::info("urdf文件:{} 解析未发现问题", display);
                    printDumpTree(*res.robot);
                }
            }
            return status;
        }
    }

    void printHelpMessage()
    {
        std::cout << "用法:\n"
                     "  urdfc [--package-root <dir>]... <command> <file.urdf> [more.urdf ...]\n"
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
                     "  urdfc --validate robot.urdf\n"
                     "  urdfc --dump-tree robot.urdf arm.urdf\n"
                     "  urdfc --validate --package-root assets/robot robot.urdf\n"
                     "\n"
                     "退出码:\n"
                     "  0 成功    1 校验发现问题    3 用法错误    4 其他错误\n";
    }

    ParsedArgs parseArgs(int argc, char *argv[])
    {
        ParsedArgs parsed;

        if (argc == 1)
        {
            std::cout << "urdfc 需要至少一个命令\n";
            printHelpHint();
            parsed.usageError = true;
            return parsed;
        }

        bool hasCommand = false;
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view arg(argv[i]);
            Options &options = parsed.options;

            if (arg == "--package-root")
            {
                if (i + 1 >= argc)
                {
                    std::cout << "--package-root 需要一个目录参数\n";
                    printHelpHint();
                    parsed.usageError = true;
                    return parsed;
                }

                std::filesystem::path root(argv[++i]);
                std::error_code ec;
                if (!std::filesystem::is_directory(root, ec))
                {
                    std::cout << "--package-root " << root.string() << " 不存在或不是目录";
                    if (ec)
                        std::cout << "（" << ec.message() << "）";
                    std::cout << "\n";
                    printHelpHint();
                    parsed.usageError = true;
                    return parsed;
                }
                options.packageRoots.emplace_back(std::move(root));
                continue;
            }

            if (arg == "--help" || arg == "--version" || arg == "--validate" ||
                arg == "--dump-tree")
            {
                if (hasCommand && options.command != arg)
                {
                    std::cout << "命令冲突：一次只能指定一个命令\n";
                    printHelpHint();
                    parsed.usageError = true;
                    return parsed;
                }
                options.command = arg;
                hasCommand = true;
                continue;
            }

            if (arg.starts_with("--"))
            {
                std::cout << "未知选项: " << arg << "\n";
                printHelpHint();
                parsed.usageError = true;
                return parsed;
            }

            // 目录不能当 URDF 文件；出现说明多半是 --package-root 后面多写了一个目录。
            std::error_code ec;
            if (std::filesystem::is_directory(arg, ec))
            {
                std::cout << "参数 " << arg << " 是目录，不能作为 URDF 文件；"
                          << "目录请用 --package-root <dir> 指定（可重复）\n";
                printHelpHint();
                parsed.usageError = true;
                return parsed;
            }

            options.files.emplace_back(arg);
        }

        if (!hasCommand)
        {
            std::cout << "urdfc 需要一个命令\n";
            printHelpHint();
            parsed.usageError = true;
            return parsed;
        }

        // --help / --version 不需要文件参数。
        if (parsed.options.command == "--help")
            parsed.showHelp = true;
        else if (parsed.options.command == "--version")
            parsed.showVersion = true;
        else if (parsed.options.files.empty())
        {
            std::cout << "urdfc 需要一个文件路径\n";
            printHelpHint();
            parsed.usageError = true;
        }

        return parsed;
    }

    RunStatus runCommand(const Options &options, core::UrdfParser &parser)
    {
        if (options.command == "--validate")
            return runValidate(options, parser);
        if (options.command == "--dump-tree")
            return runDumpTree(options, parser);
        return RunStatus::Success; // --help / --version 在 main 里处理
    }
}
