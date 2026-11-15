// urdf-cli 集成测试：直接运行已构建的 CLI 可执行文件，验证样例库的端到端行为。
//
// 路径由 CMake 生成的头文件注入（见 test/integration/CMakeLists.txt）：
//   URDF_CLI_EXE_PATH  urdf-cli 可执行文件绝对路径
//   URDF_SAMPLES_DIR   assets/samples 绝对路径
//
// 断言只使用 ASCII 标记（[Error] / robot: / root:），避免受控制台编码影响。

#include "urdf_cli_test_config.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace
{

struct CliResult
{
    int exitCode = -1;
    std::string output;
};

std::string quote(const std::string &text)
{
    return "\"" + text + "\"";
}

CliResult runCli(const std::vector<std::string> &args)
{
    std::string command = quote(URDF_CLI_EXE_PATH);
    for (const auto &arg : args)
    {
        command += " ";
        command += quote(arg);
    }
    command += " 2>&1";

#ifdef _WIN32
    // _popen 通过 cmd /c 执行；cmd 对以引号开头的命令会剥掉首尾引号，
    // 导致多参数命令被拆坏。整体再包一层引号即可（路径含空格也安全）。
    command = "\"" + command + "\"";
#endif

#ifdef _WIN32
    FILE *pipe = _popen(command.c_str(), "r");
#else
    FILE *pipe = popen(command.c_str(), "r");
#endif
    if (pipe == nullptr)
    {
        return {-1, "无法启动 urdf-cli: " + command};
    }

    std::string output;
    std::array<char, 4096> buffer{};
    while (const std::size_t n = std::fread(buffer.data(), 1, buffer.size(), pipe))
    {
        output.append(buffer.data(), n);
    }

#ifdef _WIN32
    return {_pclose(pipe), output};
#else
    const int status = pclose(pipe);
    // POSIX 的 pclose 返回 wait status，需要解出退出码。
    if (status == -1 || !WIFEXITED(status))
    {
        return {-1, output};
    }
    return {WEXITSTATUS(status), output};
#endif
}

std::vector<std::filesystem::path> collectSamples(const std::string &tier)
{
    std::vector<std::filesystem::path> files;
    const std::filesystem::path dir = std::filesystem::path(URDF_SAMPLES_DIR) / tier;

    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end;
         it.increment(ec))
    {
        if (it->is_regular_file(ec) && it->path().extension() == ".urdf")
        {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::string sampleName(const std::filesystem::path &path)
{
    return path.stem().string();
}

class GoodSampleTest : public ::testing::TestWithParam<std::filesystem::path>
{
};

TEST_P(GoodSampleTest, ValidateSucceeds)
{
    const CliResult result = runCli({"--validate", GetParam().string()});
    EXPECT_EQ(result.exitCode, 0) << result.output;
    EXPECT_EQ(result.output.find("[Error]"), std::string::npos) << result.output;
}

TEST_P(GoodSampleTest, DumpTreeSucceeds)
{
    const CliResult result = runCli({"--dump-tree", GetParam().string()});
    EXPECT_EQ(result.exitCode, 0) << result.output;
    EXPECT_NE(result.output.find("robot:"), std::string::npos) << result.output;
    EXPECT_NE(result.output.find("root:"), std::string::npos) << result.output;
}

INSTANTIATE_TEST_SUITE_P(GoodSamples, GoodSampleTest,
                         ::testing::ValuesIn(collectSamples("good")),
                         [](const ::testing::TestParamInfo<std::filesystem::path> &info)
                         { return sampleName(info.param); });

class BadSampleTest : public ::testing::TestWithParam<std::filesystem::path>
{
};

TEST_P(BadSampleTest, ValidateReportsError)
{
    const CliResult result = runCli({"--validate", GetParam().string()});
    EXPECT_EQ(result.exitCode, 1) << result.output;
    EXPECT_NE(result.output.find("[Error]"), std::string::npos) << result.output;
}

INSTANTIATE_TEST_SUITE_P(BadSamples, BadSampleTest,
                         ::testing::ValuesIn(collectSamples("bad")),
                         [](const ::testing::TestParamInfo<std::filesystem::path> &info)
                         { return sampleName(info.param); });

TEST(SampleLibrary, HasGoodAndBadSamples)
{
    EXPECT_FALSE(collectSamples("good").empty());
    EXPECT_FALSE(collectSamples("bad").empty());
}

} // namespace
