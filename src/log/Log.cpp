#include "Log.h"

#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <system_error>

namespace urdf_renderer
{
    void initLogging()
    {
        // 重复调用时直接沿用已有 logger，避免 register_logger 抛异常
        if (auto existing = spdlog::get("urdf-renderer"))
        {
            spdlog::set_default_logger(existing);
            return;
        }

        // 日志目录可能还不存在；建不出来也不影响控制台输出
        std::error_code ec;
        std::filesystem::create_directories("logs", ec);

        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        auto file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            "logs/urdf-renderer.log", 5 * 1024 * 1024, 3);

        auto logger = std::make_shared<spdlog::logger>(
            "urdf-renderer", spdlog::sinks_init_list{console_sink, file_sink});
        logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e %z] [%^%l%$] [t:%t] %v");

#ifdef NDEBUG
        logger->set_level(spdlog::level::info);
#else
        logger->set_level(spdlog::level::debug);
#endif

        spdlog::register_logger(logger); // 让全局 flush 策略覆盖到它
        spdlog::set_default_logger(logger);
        spdlog::flush_on(spdlog::level::warn);        // 警告及以上立即刷盘
        spdlog::flush_every(std::chrono::seconds(3)); // 其余最多滞后 3 秒
    }
}
