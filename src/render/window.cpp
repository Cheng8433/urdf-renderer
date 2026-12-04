#include "window.h"

// GLAD 必须先于 GLFW：GLFW 默认会包含系统 GL 头，和 GLAD 重复定义。
#define GLFW_INCLUDE_NONE
#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <stdexcept>
#include <string>

namespace
{
    // glfwGetError 会顺带清空错误码，所以失败路径里只取一次。
    std::string lastGlfwError()
    {
        const char *description = nullptr;
        glfwGetError(&description);
        return description != nullptr ? description : "未知错误";
    }
}

namespace urdf_renderer::render
{
    Window::Window(int width, int height, std::string title)
    {
        // 1. 初始化 GLFW 平台层（窗口系统、输入等）。
        if (!glfwInit())
        {
            throw std::runtime_error("GLFW 初始化失败：" + lastGlfwError());
        }

        // 2. 在创建窗口之前指定上下文版本与 profile。
        //    Core profile 去掉了兼容层的旧接口，现代 GL 教程与着色器都按它的规则写。
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

        glfwWindowHint(GLFW_SAMPLES, 4); // 4× MSAA

        // 3. 创建窗口，同时创建与之绑定的 OpenGL 上下文。
        window_ = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
        if (window_ == nullptr)
        {
            const std::string message = "创建窗口失败：" + lastGlfwError();
            glfwTerminate();
            throw std::runtime_error(message);
        }

        // 4. 让当前线程的 GL 调用作用于这个上下文。
        glfwMakeContextCurrent(window_);

        // 5. GLAD 用 GLFW 的取地址函数加载 3.3 的函数指针。
        //    返回值是加载到的最高 GL 版本号，0 表示失败。
        if (gladLoadGL(glfwGetProcAddress) == 0)
        {
            glfwDestroyWindow(window_);
            window_ = nullptr;
            glfwTerminate();
            throw std::runtime_error("GLAD 加载 OpenGL 3.3 函数失败");
        }

        // 6. 开启垂直同步：交换缓冲等待屏幕刷新，避免空转占满 CPU/GPU。
        glfwSwapInterval(1);
    }

    Window::~Window()
    {
        if (window_ != nullptr)
        {
            glfwDestroyWindow(window_);
            window_ = nullptr;
        }
        // 注意：glfwInit 是进程级初始化，多窗口时应由更外层的资源统一管理。
        glfwTerminate();
    }

    bool Window::shouldClose() const
    {
        return window_ == nullptr || glfwWindowShouldClose(window_) != 0;
    }

    void Window::requestClose()
    {
        if (window_ != nullptr)
        {
            glfwSetWindowShouldClose(window_, GLFW_TRUE);
        }
    }

    void Window::pollEvents()
    {
        glfwPollEvents();
    }

    void Window::swapBuffers()
    {
        if (window_ != nullptr)
        {
            glfwSwapBuffers(window_);
        }
    }

    bool Window::screenshotRequested()
    {
        if (window_ == nullptr)
            return false;

        const bool down = glfwGetKey(window_, GLFW_KEY_F12) == GLFW_PRESS;
        const bool edge = down && !screenshotKeyWasDown_;
        screenshotKeyWasDown_ = down;
        return edge;
    }

    void Window::framebufferSize(int &width, int &height) const
    {
        if (window_ == nullptr)
        {
            width = 0;
            height = 0;
            return;
        }
        glfwGetFramebufferSize(window_, &width, &height);
    }

    GLFWwindow *Window::handle() const
    {
        return window_;
    }
}
