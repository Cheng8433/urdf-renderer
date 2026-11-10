#include "Log.h"

#include <gtest/gtest.h>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>

#include <memory>
#include <sstream>

// 用内存 sink 抓输出，避免测试依赖真实控制台和日志文件
TEST(Log, OstreamSinkReceivesMessage)
{
    std::ostringstream oss;
    auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(oss);
    auto logger = std::make_shared<spdlog::logger>("unit-test-log", sink);
    logger->set_pattern("[%l] %v");
    logger->set_level(spdlog::level::debug);

    logger->info("hello 世界");
    logger->flush();

    const std::string out = oss.str();
    EXPECT_NE(out.find("[info] hello 世界"), std::string::npos) << "实际输出: " << out;
}

// initLogging 是进程级副作用，只验证它能被调用且默认 logger 就位
TEST(Log, InitLoggingInstallsDefaultLogger)
{
    urdf_renderer::initLogging();
    auto logger = spdlog::default_logger();
    ASSERT_TRUE(logger != nullptr);
    EXPECT_EQ(logger->name(), "urdf-renderer");
}
