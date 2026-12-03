#include "DiagnosticLog.h"

#include <spdlog/spdlog.h>

namespace urdf_renderer
{
    namespace
    {
        spdlog::level::level_enum toLogLevel(core::Severity severity)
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
    }

    void logDiagnostics(const std::vector<core::Diagnostic> &diagnostics)
    {
        for (const core::Diagnostic &d : diagnostics)
        {
            spdlog::log(toLogLevel(d.severity),
                        "severity:{},code:{},element:{},line:{},message:{}",
                        core::severityDisplayName(d.severity), d.code, d.element, d.line,
                        d.message);
        }
    }
}
