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
            window_.pollEvents(); // 先处理输入与系统事件
            // update / render
            window_.swapBuffers(); // 最后呈现
        }
        return 0;
    }
}