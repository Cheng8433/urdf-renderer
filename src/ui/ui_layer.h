#pragma once

#include "diagnostic/Diagnostic.h"

#include <filesystem>
#include <optional>
#include <vector>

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
    // 最近一次 URDF 加载的结果快照。
    // 与 core::ParseResult 不同：失败时也保留（ok=false + 诊断），且不持有模型副本
    // （模型是 App::model_ 的职责）——避免“诊断换了、robot 没换”的不一致状态。
    struct LoadReport
    {
        std::filesystem::path path; // 为空表示尚未加载过
        bool ok = false;
        std::vector<core::Diagnostic> diagnostics;
    };

    // 一次截图尝试的结果：App 落盘后回填，UI 用弹窗展示，避免“点了没反应”。
    struct ScreenshotReport
    {
        bool ok = false;
        std::filesystem::path path; // 目标路径（成功失败都有）
        std::string error;          // 失败原因，成功时为空
    };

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

        // model / load 只读；state 是运行期可变状态，控件的修改直接写入 state。
        void draw(const core::RobotModel &model, scene::SceneState &state, const LoadReport &load);

        void endFrame();

        std::optional<std::filesystem::path> takeUrdfRequest();

        // 用户在界面里请求退出；由 App 消费并决定如何执行（走 Window 的统一关闭路径）。
        bool takeCloseRequest();

        // 用户点击“截图”按钮；与 F12 一样由 App 在下一帧渲染后统一落盘。
        bool takeScreenshotRequest();

        // App 落盘后调用；下一帧 draw 时以模态弹窗展示结果。
        void reportScreenshot(ScreenshotReport report);

        // 把鼠标拖拽/滚轮写进 state.camera。
        void updateCameraInput(scene::SceneState &state);

    private:
        // 把世界坐标轴端点投影到屏幕，用 ImGui 背景列表贴 X/Y/Z 字母
        void drawAxisLabels(const scene::SceneState &state);

        GLFWwindow *window_{nullptr};        // 非拥有指针，仅用于初始化 ImGui 后端
        ImGuiContext *context_{nullptr};     // 拥有：CreateContext 创建，DestroyContext 释放
        std::optional<std::filesystem::path> pendingUrdf_;
        bool closeRequested_{false};         // UI 只记录意图，不直接操作窗口
        bool screenshotRequested_{false};
        std::optional<ScreenshotReport> screenshotReport_; // 待展示的截图结果
        bool screenshotPopupPending_{false};               // 需要 OpenPopup 一次
    };
}
