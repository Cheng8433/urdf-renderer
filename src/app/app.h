#pragma once

#include "model/RobotModel.h"
#include "scene_state.h"
#include "window.h"

namespace urdf_renderer::app
{
    class App
    {
    public:
        App();
        int run();

    private:
        // 顺序即生命周期：窗口先构造、最后析构，UI 不能比它活得久。
        render::Window window_{1280, 720, "urdfr"};
        core::RobotModel model_; // 只读领域数据
        SceneState state_;       // 运行期可变状态

        // 待实现：render::Renderer renderer_;  ui::UiLayer ui_{window_.handle()};
    };
}