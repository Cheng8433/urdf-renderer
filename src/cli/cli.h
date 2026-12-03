#pragma once

#include <filesystem>
#include <string_view>
#include <vector>

namespace urdf_renderer::core
{
    class UrdfParser;
}

namespace urdf_renderer::cli
{
    // 一次命令行调用的解析结果。
    struct Options
    {
        std::string_view command; // 指向 argv，生命周期与 main 一致
        std::vector<std::filesystem::path> files;
        std::vector<std::filesystem::path> packageRoots;
    };

    struct ParsedArgs
    {
        Options options;
        bool showHelp{false};
        bool showVersion{false};
        bool usageError{false}; // 解析失败时已向 stdout 打印原因
    };

    // 解析 argv；不执行任何文件读取。
    ParsedArgs parseArgs(int argc, char *argv[]);

    void printHelpMessage();

    enum class RunStatus
    {
        Success,
        InvalidInput,   // 文件路径不存在等用法问题
        ProblemsFound   // URDF 解析/校验发现问题
    };

    // 按 options.command 执行 --validate / --dump-tree。
    RunStatus runCommand(const Options &options, core::UrdfParser &parser);
}
