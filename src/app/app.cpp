#include "app.h"
#include "ui_layer.h"
#include "render.h"
#include "window.h"
#include "kinematics/Transform.h"
#include "Log.h"
#include "diagnostic/Diagnostic.h"

namespace
{
    namespace core = urdf_renderer::core;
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
    void logDiagnostics(const std::vector<core::Diagnostic> &diagnostics)
    {
        for (const auto &d : diagnostics)
        {
            spdlog::log(toLogLevel(d.severity), "severity:{},code:{},element:{},line:{},message:{}",
                        to_string(d.severity), d.code, d.element, d.line, d.message);
        }
    }
}
namespace urdf_renderer::app
{
    App::App()
    {
        // 临时调试模型：不读 URDF 文件，用于验证 FK → 世界位姿 → GPU 绘制的整条链路。
        // 接入解析器后删掉这段。
        model_.name = "debug";
        model_.root_link = "base";

        core::Link base;
        base.name = "base";

        core::Visual visual;
        visual.name = "box";
        visual.geometry.shape = core::BoxGeometry{glm::dvec3(1.0, 0.5, 0.3)};
        visual.material.color = core::Color{glm::dvec4(0.90, 0.45, 0.20, 1.0)};
        base.visuals.push_back(visual);

        model_.links.emplace("base", base);
    }
    void App::loadModel(const std::filesystem::path &path)
    {
        spdlog::info("加载 URDF: {}", path.string());

        const core::ParseResult result = parser_.parseFile(path);
        logDiagnostics(result.diagnostics); // 成功时的 warning 也一并记录
        if (!result.ok())
        {
            // 失败保留当前模型，诊断信息已写入日志
            return;
        }

        model_ = *result.robot; // 解析成功才替换
        state_.jointPositions.clear();

        // 渲染器目前只绘制 box；统计其余几何体，避免“加载成功但看不见”无从判断。
        std::size_t boxVisuals = 0;
        std::size_t otherVisuals = 0;
        for (const auto &entry : model_.links)
        {
            for (const auto &visual : entry.second.visuals)
            {
                if (core::getGeometryType(visual.geometry) == core::Geomtype::Box)
                    ++boxVisuals;
                else
                    ++otherVisuals;
            }
        }
        spdlog::info("模型 {} 加载成功: links={}, joints={}, box visuals={}, 其他 visuals={}",
                     model_.name, model_.links.size(), model_.joints.size(), boxVisuals,
                     otherVisuals);
    }
    int App::run()
    {
        while (!window_.shouldClose())
        {
            window_.pollEvents(); // 先处理输入与系统事件

            // 先消费上一帧 UI 发出的加载请求，再统一算本帧世界位姿。
            if (auto path = uiLayer_.takeUrdfRequest())
            {
                loadModel(*path);
            }
            
            if (uiLayer_.takeCloseRequest())
            {
                window_.requestClose();
            }

            const std::unordered_map<std::string, glm::dmat4> world =
                core::kinematics::computeWorldTransforms(model_, state_.jointPositions);

            uiLayer_.beginFrame();                 // ImGui 开始收集控件
            renderer_.draw(model_, state_, world); // 先画 3D 场景（清屏、投影、着色）
            uiLayer_.draw(model_, state_);         // 构建面板，修改 state_
            uiLayer_.endFrame();
            window_.swapBuffers(); // 最后呈现
        }
        return 0;
    }
}