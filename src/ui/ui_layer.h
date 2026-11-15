#pragma once

struct GLFWwindow;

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

    private:
        GLFWwindow *window_{nullptr}; // 非拥有指针，仅用于初始化 ImGui 后端
    };
}
