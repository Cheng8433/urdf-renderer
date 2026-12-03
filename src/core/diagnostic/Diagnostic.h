#pragma once

#include <string>
#include <utility>
#include <vector>

namespace urdf_renderer::core
{
    enum class Severity
    {
        Info,
        Warning,
        Error
    };

    struct Diagnostic
    {
        Severity severity{Severity::Error};
        std::string code;
        std::string element;
        int line = 0;
        std::string message;
    };

    inline void addDiagnostic(std::vector<Diagnostic> &out, Severity severity, std::string code,
                              std::string element, int line, std::string message)
    {
        out.push_back({severity, std::move(code), std::move(element), line, std::move(message)});
    }

    inline void addError(std::vector<Diagnostic> &out, std::string code, std::string element, int line,
                         std::string message)
    {
        addDiagnostic(out, Severity::Error, std::move(code), std::move(element), line, std::move(message));
    }

    inline void addWarning(std::vector<Diagnostic> &out, std::string code, std::string element, int line,
                           std::string message)
    {
        addDiagnostic(out, Severity::Warning, std::move(code), std::move(element), line, std::move(message));
    }

    inline void addInfo(std::vector<Diagnostic> &out, std::string code, std::string element, int line,
                        std::string message)
    {
        addDiagnostic(out, Severity::Info, std::move(code), std::move(element), line, std::move(message));
    }

    inline const char *severityName(Severity severity)
    {
        switch (severity)
        {
        case Severity::Info:
            return "info";
        case Severity::Warning:
            return "warning";
        case Severity::Error:
            return "error";
        }
        return "unknown";
    }

    // 面向用户的显示名（首字母大写），CLI 输出与日志共用。
    inline const char *severityDisplayName(Severity severity)
    {
        switch (severity)
        {
        case Severity::Info:
            return "Info";
        case Severity::Warning:
            return "Warning";
        case Severity::Error:
            return "Error";
        }
        return "Unknown";
    }
}
