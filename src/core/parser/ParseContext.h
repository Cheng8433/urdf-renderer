#pragma once

#include "diagnostic/Diagnostic.h"
#include "parser/UrdfParser.h"

#include <filesystem>
#include <string>
#include <vector>

namespace urdf_renderer::core::detail
{
    struct ParseContext
    {
        const ParseOptions &options;
        std::filesystem::path base_dir;
        std::vector<Diagnostic> diagnostics;

        void add(Severity severity, std::string code, std::string element, int line, std::string message)
        {
            addDiagnostic(diagnostics, severity, std::move(code), std::move(element), line, std::move(message));
        }

        void error(std::string code, std::string element, int line, std::string message)
        {
            addError(diagnostics, std::move(code), std::move(element), line, std::move(message));
        }

        void warning(std::string code, std::string element, int line, std::string message)
        {
            addWarning(diagnostics, std::move(code), std::move(element), line, std::move(message));
        }

        void info(std::string code, std::string element, int line, std::string message)
        {
            addInfo(diagnostics, std::move(code), std::move(element), line, std::move(message));
        }
    };
}
