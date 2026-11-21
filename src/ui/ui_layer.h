#pragma once
#include <filesystem>
#include <optional>

struct GLFWwindow;
struct ImGuiContext;

namespace urdf_renderer::core
{
    struct RobotModel;
}

namespace urdf_renderer::scene
{
    struct SceneState;
}

namespace urdf_renderer::ui
{
    // Dear ImGui 界面层：负责上下文与 GLFW/OpenGL3 后端的生命周期，
    // 以及每帧的控件构建与提交；只处理 2D 控件，不绘制 3D 场景。
    class UiLayer
    {
    public:
        explicit UiLayer(GLFWwindow *window);
        ~UiLayer();

        UiLayer(const UiLayer &) = delete;
        UiLayer &operator=(const UiLayer &) = delete;
        UiLayer(UiLayer &&) = delete;
        UiLayer &operator=(UiLayer &&) = delete;

        // 每帧固定顺序：beginFrame -> draw -> endFrame。
        void beginFrame();

        // model 只读；state 是运行期可变状态，控件的修改直接写入 state。
        void draw(const core::RobotModel &model, scene::SceneState &state);

        void endFrame();

        std::optional<std::filesystem::path> takeUrdfRequest();

        // 用户在界面里请求退出；由 App 消费并决定如何执行（走 Window 的统一关闭路径）。
        bool takeCloseRequest();

        // 把鼠标拖拽/滚轮写进 state.camera。
        void updateCameraInput(scene::SceneState &state);

    private:
        GLFWwindow *window_{nullptr};        // 非拥有指针，仅用于初始化 ImGui 后端
        ImGuiContext *context_{nullptr};     // 拥有：CreateContext 创建，DestroyContext 释放
        std::optional<std::filesystem::path> pendingUrdf_;
        bool closeRequested_{false};         // UI 只记录意图，不直接操作窗口
    };
}
