#include "app.h"
#include "debug_model.h"
#include "ground.h"
#include "ui_layer.h"
#include "render.h"
#include "window.h"
#include "kinematics/Transform.h"
#include "DiagnosticLog.h"
#include "Log.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    namespace core = urdf_renderer::core;

    // 在 screenshots/ 下取第一个未被占用的文件名，避免覆盖已有截图。
    std::filesystem::path nextScreenshotPath()
    {
        const std::filesystem::path dir = "screenshots";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        for (int i = 0;; ++i)
        {
            const std::string name =
                i == 0 ? "screenshot.png" : "screenshot_" + std::to_string(i) + ".png";
            const std::filesystem::path candidate = dir / name;
            if (!std::filesystem::exists(candidate, ec))
                return candidate;
        }
    }
}
namespace urdf_renderer::app
{

    App::App()
        : renderer_(resources_)
    {
        model_ = makeDebugModel();
        state_.groundZ = static_cast<float>(scene::computeGroundZ(
            model_, core::kinematics::computeWorldTransforms(model_, state_.jointPositions)));
    }
    void App::loadModel(const std::filesystem::path &path)
    {
        spdlog::info("加载 URDF: {}", path.string());

        core::ParseResult result = parser_.parseFile(path);
        logDiagnostics(result.diagnostics); // 成功时的 warning 也一并记录

        // 失败时不动 model_，继续显示上一次加载成功的模型。
        lastLoad_ = ui::LoadReport{path, result.ok(), std::move(result.diagnostics)};
        if (!result.ok())
            return;

        model_ = std::move(*result.robot);
        state_.jointPositions.clear();

        // 地面网格贴到新模型的最低点；按零位形算一次，不随关节动画跳动。
        state_.groundZ = static_cast<float>(scene::computeGroundZ(
            model_, core::kinematics::computeWorldTransforms(model_, state_.jointPositions)));

        // 按几何类型统计 visual，便于判断模型是否真的被画出来。
        std::size_t boxVisuals = 0;
        std::size_t sphereVisuals = 0;
        std::size_t cylinderVisuals = 0;
        std::size_t meshVisuals = 0;
        for (const auto &entry : model_.links)
        {
            for (const auto &visual : entry.second.visuals)
            {
                switch (core::getGeometryType(visual.geometry))
                {
                case core::Geomtype::Box:
                    ++boxVisuals;
                    break;
                case core::Geomtype::Sphere:
                    ++sphereVisuals;
                    break;
                case core::Geomtype::Cylinder:
                    ++cylinderVisuals;
                    break;
                case core::Geomtype::Mesh:
                    ++meshVisuals;
                    break;
                }
            }
        }
        spdlog::info("模型 {} 加载成功: links={}, joints={}, visuals box={} sphere={} cylinder={} mesh={}",
                     model_.name, model_.links.size(), model_.joints.size(), boxVisuals,
                     sphereVisuals, cylinderVisuals, meshVisuals);
    }
    bool App::saveScreenshot(const std::filesystem::path &path)
    {
        int width = 0;
        int height = 0;
        window_.framebufferSize(width, height);

        const std::vector<std::uint8_t> pixels = renderer_.captureBackbuffer(width, height);
        if (pixels.empty())
        {
            spdlog::warn("截图失败：帧缓冲读取为空（{}x{}）", width, height);
            uiLayer_.reportScreenshot({false, path, "帧缓冲读取为空，无法取得像素"});
            return false;
        }

        std::string error;
        if (!resources_.saveImage(path, width, height, pixels.data(), &error))
        {
            spdlog::error("截图保存失败: {}", error);
            uiLayer_.reportScreenshot({false, path, std::move(error)});
            return false;
        }
        spdlog::info("截图已保存: {} ({}x{})", path.string(), width, height);
        uiLayer_.reportScreenshot({true, path, {}});
        return true;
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
            uiLayer_.updateCameraInput(state_);    // 先处理拖拽，本帧就用新视角
            renderer_.draw(model_, state_, world); // 先画 3D 场景（清屏、投影、着色）

            // 截图必须在 UI 绘制之前：此刻后缓冲里只有 3D 场景，不含 ImGui 面板。
            const bool shotKey = window_.screenshotRequested();
            const bool shotUi = uiLayer_.takeScreenshotRequest();
            if (shotKey || shotUi)
                saveScreenshot(nextScreenshotPath());

            uiLayer_.draw(model_, state_, lastLoad_); // 构建面板，修改 state_
            uiLayer_.endFrame();
            window_.swapBuffers(); // 最后呈现
        }
        return 0;
    }
}