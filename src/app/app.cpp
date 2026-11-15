#include "app.h"

namespace urdf_renderer::app
{
    App::App()
    {
    }
    int App::run()
    {
        while (!window_.shouldClose())
        {
            window_.pollEvents();           // 先处理输入与系统事件
            uiLayer_.beginFrame();               // ImGui 开始收集控件
            renderer_.draw(model_, state_); // 先画 3D 场景（清屏、投影、着色）
            uiLayer_.draw(model_, state_);       // 构建面板，修改 state_
            uiLayer_.endFrame();
            window_.swapBuffers(); // 最后呈现
        }
        return 0;
    }
}