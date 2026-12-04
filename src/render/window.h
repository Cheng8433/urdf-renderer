#pragma once

#include <string>

struct GLFWwindow;

namespace urdf_renderer::render
{
    // 平台窗口与 OpenGL 上下文（RAII）。
    // 构造完成时 GLFW 已初始化、3.3 Core 上下文已创建、GLAD 已加载可用。
    // 当前只支持进程内单窗口：析构会调用 glfwTerminate。
    class Window
    {
    public:
        Window(int width, int height, std::string title);
        ~Window();

        Window(const Window &) = delete;
        Window &operator=(const Window &) = delete;
        Window(Window &&) = delete;
        Window &operator=(Window &&) = delete;

        bool shouldClose() const;
        void requestClose();
        void pollEvents();
        void swapBuffers();

        bool screenshotRequested();

        // 返回帧缓冲尺寸（像素），高 DPI 下可能与窗口逻辑尺寸不同。
        void framebufferSize(int &width, int &height) const;
        GLFWwindow *handle() const;

    private:
        GLFWwindow *window_{nullptr};
        bool screenshotKeyWasDown_{false};
    };
}
