#pragma once

#include "model/RobotModel.h"
#include "parser/UrdfParser.h"
#include "scene_state.h"
#include "ui_layer.h"
#include "render.h"
#include "window.h"

#include <filesystem>

namespace urdf_renderer::app
{
    class App
    {
    public:
        App();
        int run();

    private:
        // 顺序即生命周期：窗口先构造、最后析构，UI 不能比它活得久。
        void loadModel(const std::filesystem::path &path);
        render::Window window_{1280, 720, "urdfr"};
        render::Renderer renderer_;
        core::RobotModel model_; // 当前显示的模型：只在解析成功时替换
        core::UrdfParser parser_;
        scene::SceneState state_;               // 运行期可变状态
        ui::UiLayer uiLayer_{window_.handle()}; // UI 层依赖 window_，必须后构造
        ui::LoadReport lastLoad_;               // 最近一次加载尝试，成败都记录，供面板显示
    };
}
