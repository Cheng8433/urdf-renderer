#include "ui_layer.h"

#include "imgui.h"

#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <nfd.hpp>

// 头文件只做前置声明；这里需要读取模型名与统计信息。
#include "model/RobotModel.h"
// 后端只需要窗口句柄，不需要 GL 头；避免 GLFW 引入与项目加载器冲突的 GL 定义。
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <stdexcept>

// NFD 的“原生”字符串在 Windows 上是 wchar_t，Linux 上是 UTF-8 char；
// 过滤器字面量按平台选宽/窄字符，返回值直接交给 std::filesystem::path。
#if defined(_WIN32)
#define NFD_TEXT(x) L##x
#else
#define NFD_TEXT(x) x
#endif

namespace
{
    const nfdnfilteritem_t kUrdfFilters[] = {
        {NFD_TEXT("URDF 文件 (*.urdf)"), NFD_TEXT("urdf")},
    };
}

namespace urdf_renderer::ui
{

    UiLayer::UiLayer(GLFWwindow *window) : window_(window)
    {
        IMGUI_CHECKVERSION();
        context_ = ImGui::CreateContext();
        ImGui::SetCurrentContext(context_);

        ImGuiIO &io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // 用了 docking 分支才需要

        // 默认字体只有拉丁字形；换成系统里带汉字的字体，中文才会正常显示。
        // 后端支持 RendererHasTextures，字形按需加载，无需 GlyphRanges。
        IM_ASSERT(io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc", 18.0f) != nullptr);

        if (!ImGui_ImplGlfw_InitForOpenGL(window_, true))
        {
            ImGui::DestroyContext(context_);
            context_ = nullptr;
            throw std::runtime_error("ImGui GLFW 后端初始化失败");
        }
        if (!ImGui_ImplOpenGL3_Init("#version 330 core"))
        {
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext(context_);
            context_ = nullptr;
            throw std::runtime_error("ImGui OpenGL3 后端初始化失败");
        }
        if (NFD::Init() != NFD_OKAY)
        {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext(context_);
            context_ = nullptr;
            throw std::runtime_error("文件对话框后端初始化失败");
        }
    };

    // 析构（顺序与构造完全相反）
    UiLayer::~UiLayer()
    {
        NFD::Quit();                  // 释放文件对话框后端（与构造函数顺序相反）
        ImGui_ImplOpenGL3_Shutdown(); // 释放 shader/VBO/纹理
        ImGui_ImplGlfw_Shutdown();    // 卸载 GLFW 回调
        ImGui::DestroyContext(context_);
        context_ = nullptr;
    }

    void UiLayer::beginFrame()
    {
        ImGui_ImplOpenGL3_NewFrame(); // 让后端准备新帧
        ImGui_ImplGlfw_NewFrame();    // 把窗口事件搬进 ImGuiIO
        ImGui::NewFrame();            // 核心开始记录 UI
    }

    std::optional<std::filesystem::path> UiLayer::takeUrdfRequest()
    {
        auto path = std::move(pendingUrdf_);
        pendingUrdf_.reset(); // move 后源 optional 仍 engaged，需要清空
        return path;
    }

    bool UiLayer::takeCloseRequest()
    {
        const bool requested = closeRequested_;
        closeRequested_ = false; // 读一次即清空，避免重复触发
        return requested;
    }
    void UiLayer::draw(const core::RobotModel &model, scene::SceneState &)
    {
        // 面板布局待实现：后续在这里按 ImGui::Begin/End 组织控件。
        ImGui::Begin("控制面板");

        // 载入反馈：让“文件确实被解析并替换”在界面上可见。
        ImGui::Text("模型: %s", model.getName().empty() ? "(未加载)" : model.getName().c_str());
        ImGui::Text("links: %zu   joints: %zu", model.links.size(), model.joints.size());

        if (ImGui::Button("打开 URDF..."))
        {
            // UniquePathN 用“原生”字符：Windows 为 wchar_t，Linux 为 UTF-8 char。
            NFD::UniquePathN outPath;
            if (NFD::OpenDialog(outPath, kUrdfFilters, 1) == NFD_OKAY)
                pendingUrdf_ = std::filesystem::path(outPath.get());
        }

        if (ImGui::Button("退出渲染器"))
        {
            closeRequested_ = true;
        }
        ImGui::End();
    }

    void UiLayer::endFrame()
    {
        ImGui::Render();                                        // 核心产出 ImDrawData
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData()); // 后端画到默认帧缓冲
    }
}