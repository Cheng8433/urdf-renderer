#include "cli.h"
#include "Log.h"
#include "parser/UrdfParser.h"

#include <iostream>
#include <utility>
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

    constexpr int to_int(ExitCode code) noexcept
    {
        return static_cast<int>(code);
    }

    void LogVersionMessage()
    {
        spdlog::info("urdfc version: {} build_date: {}", URDF_RENDERER_VERSION,
                     URDF_RENDERER_BUILD_DATE);
    }
}

int main(int argc, char *argv[])
{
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

    urdf_renderer::cli::ParsedArgs args = urdf_renderer::cli::parseArgs(argc, argv);
    if (args.usageError)
        return finish(ExitCode::UsageError);

    if (args.showHelp)
    {
        urdf_renderer::cli::printHelpMessage();
        return finish(ExitCode::Success);
    }
    if (args.showVersion)
    {
        std::cout << "urdfc " << URDF_RENDERER_VERSION << " (build " << URDF_RENDERER_BUILD_DATE
                  << ")\n";
        return finish(ExitCode::Success);
    }

    urdf_renderer::core::UrdfParser parser{
        urdf_renderer::core::ParseOptions{std::move(args.options.packageRoots)}};

    switch (urdf_renderer::cli::runCommand(args.options, parser))
    {
    case urdf_renderer::cli::RunStatus::Success:
        return finish(ExitCode::Success);
    case urdf_renderer::cli::RunStatus::InvalidInput:
        return finish(ExitCode::UsageError);
    case urdf_renderer::cli::RunStatus::ProblemsFound:
        return finish(ExitCode::SomeValidateFalse);
    }
    return finish(ExitCode::OtherError);
}
