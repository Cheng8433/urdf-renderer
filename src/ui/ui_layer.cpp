#include "ui_layer.h"
#include "scene_state.h"

#include "imgui.h"

#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <nfd.hpp>

#include "kinematics/Transform.h"
#include "model/RobotModel.h"
#include "pathUtils.h"

// 后端只需要窗口句柄，不需要 GL 头；避免 GLFW 引入与项目加载器冲突的 GL 定义。
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <stdexcept>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <system_error>
#include <string>
#include <vector>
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

    constexpr float kRotateSpeed = 0.3f; // 度 / 像素
    constexpr float kPitchLimit = 89.0f; // 防止 up 向量退化
    constexpr float kMinDist = 0.2f;
    constexpr float kMaxDist = 100.0f;

    // 诊断颜色：Error 红、Warning 琥珀、Info 灰。
    const ImVec4 kDiagErrorColor(0.95f, 0.40f, 0.40f, 1.0f);
    const ImVec4 kDiagWarningColor(0.95f, 0.75f, 0.30f, 1.0f);
    const ImVec4 kDiagInfoColor(0.62f, 0.66f, 0.72f, 1.0f);
    const ImVec4 kDiagOkColor(0.45f, 0.85f, 0.55f, 1.0f);

    bool matchesFilter(std::string_view name, std::string_view filter)
    {
        if (filter.empty())
            return true;

        auto equal_cli = [](const char &a, const char &b)
        {
            return std::tolower((unsigned char)a) == std::tolower((unsigned char)b);
        };

        return std::search(name.begin(), name.end(), filter.begin(), filter.end(), equal_cli) != name.end();
    }
}

namespace urdf_renderer::ui
{

    UiLayer::UiLayer(GLFWwindow *window) : window_(window)
    {
        IMGUI_CHECKVERSION();
        context_ = ImGui::CreateContext();
        ImGui::SetCurrentContext(context_);

        ImGuiStyle &s = ImGui::GetStyle();
        s.FramePadding = ImVec2(8, 5);
        s.ItemSpacing = ImVec2(8, 8);
        s.WindowPadding = ImVec2(12, 12);
        s.FrameRounding = 4.0f;
        s.ScrollbarSize = 14.0f;
        s.ButtonTextAlign = ImVec2(0.5f, 0.5f); // 文字居中

        ImGuiIO &io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

        // 默认字体只有拉丁字形；优先加载系统里带汉字的字体，中文才会正常显示。
        // 后端支持 RendererHasTextures，字形按需加载，无需 GlyphRanges。
        const char *const kCjkFontCandidates[] = {
            "C:/Windows/Fonts/msyh.ttc",   // 微软雅黑（Windows）
            "C:/Windows/Fonts/simhei.ttf", // 黑体
            "/System/Library/Fonts/PingFang.ttc",
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        };
        bool fontLoaded = false;
        for (const char *path : kCjkFontCandidates)
        {
            std::error_code ec;
            if (!std::filesystem::exists(path, ec))
                continue;
            if (io.Fonts->AddFontFromFileTTF(path, 18.0f) != nullptr)
            {
                fontLoaded = true;
                break;
            }
        }
        // 找不到中文字体时退回内置字体：中文显示为方块，但不至于启动即断言退出。
        if (!fontLoaded)
            io.Fonts->AddFontDefault();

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

    bool UiLayer::takeScreenshotRequest()
    {
        const bool requested = screenshotRequested_;
        screenshotRequested_ = false;
        return requested;
    }

    void UiLayer::reportScreenshot(ScreenshotReport report)
    {
        screenshotReport_ = std::move(report);
        screenshotPopupPending_ = true; // 下一帧 draw 时 OpenPopup 一次
    }

    void UiLayer::updateCameraInput(scene::SceneState &state)
    {
        ImGuiIO &io = ImGui::GetIO();
        // 鼠标正压在面板上时不操作相机，避免拖控件顺便转了视角
        if (io.WantCaptureMouse)
            return;

        scene::OrbitCamera &cam = state.camera;

        // 左键拖动：环绕（yaw 随水平位移，pitch 随垂直位移）
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
        {
            cam.yaw -= io.MouseDelta.x * kRotateSpeed;
            cam.pitch += io.MouseDelta.y * kRotateSpeed;
            cam.pitch = std::clamp(cam.pitch, -kPitchLimit, kPitchLimit);
        }

        // 右键拖动：平移环绕中心（沿相机 right/up，速度随距离缩放）
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f))
        {
            const glm::vec3 eye = scene::orbitEye(cam);
            const glm::vec3 fwd = glm::normalize(cam.target - eye);
            const glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0.0f, 0.0f, 1.0f)));
            const glm::vec3 up = glm::cross(right, fwd);
            const float scale = cam.distance * 0.0015f;
            cam.target += (-right * io.MouseDelta.x + up * io.MouseDelta.y) * scale;
        }

        // 滚轮：按比例缩放距离
        if (io.MouseWheel != 0.0f)
        {
            cam.distance *= std::pow(0.9f, io.MouseWheel);
            cam.distance = std::clamp(cam.distance, kMinDist, kMaxDist);
        }
    }
    void UiLayer::draw(const core::RobotModel &model, scene::SceneState &state,
                       const LoadReport &load)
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

        // 截图只截 3D 画面（不含 ImGui 面板），因此请求延后到下一帧渲染后执行。
        if (ImGui::Button("截图 (PNG)"))
        {
            screenshotRequested_ = true;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("快捷键 F12");

        ImGui::Separator();
        if (ImGui::CollapsingHeader("解析诊断", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (load.path.empty())
            {
                ImGui::TextDisabled("尚未加载 URDF 文件");
            }
            else
            {
                ImGui::Text("文件: %s", utils::pathToUtf8(load.path.filename()).c_str());
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", utils::pathToUtf8(load.path).c_str());

                std::size_t errors = 0;
                std::size_t warnings = 0;
                for (const core::Diagnostic &d : load.diagnostics)
                {
                    if (d.severity == core::Severity::Error)
                        ++errors;
                    else if (d.severity == core::Severity::Warning)
                        ++warnings;
                }

                if (load.ok)
                {
                    if (warnings == 0)
                        ImGui::TextColored(kDiagOkColor, "加载成功，未发现问题");
                    else
                        ImGui::TextColored(kDiagWarningColor, "加载成功，%zu 条警告", warnings);
                }
                else
                {
                    ImGui::TextColored(kDiagErrorColor,
                                       "加载失败（%zu 条错误，%zu 条警告），仍显示上一次的模型",
                                       errors, warnings);
                }

                if (!load.diagnostics.empty())
                {
                    ImGui::BeginChild("##diagnostics", ImVec2(0.0f, 140.0f),
                                      ImGuiChildFlags_Borders);
                    for (const core::Diagnostic &d : load.diagnostics)
                    {
                        const ImVec4 &color = d.severity == core::Severity::Error ? kDiagErrorColor
                                              : d.severity == core::Severity::Warning
                                                  ? kDiagWarningColor
                                                  : kDiagInfoColor;
                        const std::string line = d.line > 0 ? std::to_string(d.line) : "?";
                        ImGui::TextColored(color, "行 %s · [%s] %s（%s）", line.c_str(),
                                           d.element.empty() ? "-" : d.element.c_str(),
                                           d.message.c_str(), d.code.c_str());
                    }
                    ImGui::EndChild();
                }
            }
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader("视角", ImGuiTreeNodeFlags_DefaultOpen))
        {
            scene::OrbitCamera &cam = state.camera;

            if (ImGui::Button("重置"))
                cam = scene::OrbitCamera{}; // 回到默认 45° 视角
            ImGui::SameLine();
            if (ImGui::Button("前视"))
            {
                cam.yaw = -90.0f;
                cam.pitch = 0.0f;
            }
            ImGui::SameLine();
            if (ImGui::Button("侧视"))
            {
                cam.yaw = 0.0f;
                cam.pitch = 0.0f;
            }
            ImGui::SameLine();
            if (ImGui::Button("顶视"))
            {
                cam.yaw = -90.0f;
                cam.pitch = 89.0f;
            }

            ImGui::SliderFloat("方位角", &cam.yaw, -180.0f, 180.0f, "%.0f°");
            ImGui::SliderFloat("仰角", &cam.pitch, -kPitchLimit, kPitchLimit, "%.0f°");
            // 与滚轮共用同一范围；对数刻度让 0.2–100 m 都能精细调节。
            ImGui::SliderFloat("距离", &cam.distance, kMinDist, kMaxDist, "%.2f m",
                               ImGuiSliderFlags_Logarithmic);
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader("光照", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::SliderFloat("环境光", &state.ambient, 0.0f, 1.0f, "%.2f");
            ImGui::SliderFloat("方向光强度", &state.lightIntensity, 0.0f, 3.0f, "%.2f");
            ImGui::SliderFloat("光源方位", &state.lightAzimuth, -180.0f, 180.0f, "%.0f°");
            ImGui::SliderFloat("光源仰角", &state.lightElevation, -89.0f, 89.0f, "%.0f°");
            ImGui::SliderFloat("高光强度", &state.specular, 0.0f, 1.0f, "%.2f");
            ImGui::SliderFloat("高光锐度", &state.shininess, 2.0f, 128.0f, "%.0f");
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader("关节运动", ImGuiTreeNodeFlags_DefaultOpen))
        {
            static char filter[64] = "";
            ImGui::InputTextWithHint("##joint_filter", "搜索关节名…", filter, sizeof(filter));
            ImGui::BeginChild("##joint_list", ImVec2(0, 180), ImGuiChildFlags_Borders);
            for (const auto &[name, joint] : model.joints)
            {
                const auto range = core::jointRange(joint);
                if (!range)
                    continue;
                core::JointRange jr = *range;
                if (jr.lower > jr.upper)
                    continue;
                if (!matchesFilter(name, filter))
                    continue; // 大小写不敏感子串
                if (joint.mimic)
                {
                    // mimic 只读：值由主关节推出
                    ImGui::Text("%s = %.3f rad（联动）", name.c_str(),
                                core::kinematics::jointValue(model, name, state.jointPositions));
                    continue;
                }
                // 只显示 revolute / continuous / prismatic；fixed 隐藏
                double &q = state.jointPositions[name];
                float value = static_cast<float>(q);
                if (ImGui::SliderFloat(name.c_str(), &value, jr.lower, jr.upper, "%.3f"))
                    q = std::clamp<double>(value, jr.lower, jr.upper);
            }

            ImGui::EndChild();

            if (ImGui::Button("一键回零"))
                state.jointPositions.clear();
        }

        ImGui::Separator();
        ImGui::Checkbox("显示 visual", &state.showVisual);
        ImGui::Checkbox("显示地面网格", &state.showGrid);
        ImGui::Checkbox("显示坐标轴", &state.showAxes);

        ImGui::End();

        // 截图结果弹窗：App 落盘后已回填结果，这里只负责展示与关闭。
        if (screenshotPopupPending_)
        {
            ImGui::OpenPopup("截图结果");
            screenshotPopupPending_ = false;
            // 首次出现时居中，避免贴在左上角。
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                                    ImVec2(0.5f, 0.5f));
        }
        if (ImGui::BeginPopupModal("截图结果", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            if (screenshotReport_ && screenshotReport_->ok)
            {
                ImGui::TextColored(kDiagOkColor, "截图已保存");
                ImGui::TextWrapped("%s", utils::pathToUtf8(screenshotReport_->path).c_str());
            }
            else
            {
                ImGui::TextColored(kDiagErrorColor, "截图失败");
                if (screenshotReport_)
                    ImGui::TextWrapped("%s", screenshotReport_->error.c_str());
            }

            ImGui::Spacing();
            if (ImGui::Button("好", ImVec2(120.0f, 0.0f)))
            {
                screenshotReport_.reset();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // 面板画完后再贴轴名：背景列表在所有 ImGui 窗口之下，不会盖住控件。
        if (state.showAxes)
            drawAxisLabels(state);
    }

    void UiLayer::drawAxisLabels(const scene::SceneState &state)
    {
        const ImGuiIO &io = ImGui::GetIO();
        const ImVec2 screen_size = io.DisplaySize;
        if (screen_size.x <= 0.0f || screen_size.y <= 0.0f)
            return;

        // 与 Renderer::draw 共用 scene::viewMatrix / projectionMatrix，投影结果才能和 3D 轴线对齐。
        const float aspect = screen_size.x / screen_size.y;
        const glm::mat4 view = scene::viewMatrix(state.camera);
        const glm::mat4 projection = scene::projectionMatrix(aspect);
        const glm::mat4 view_projection = projection * view;

        const glm::vec3 tips[3] = {
            {scene::kAxisLength, 0.0f, 0.0f},
            {0.0f, scene::kAxisLength, 0.0f},
            {0.0f, 0.0f, scene::kAxisLength}};
        const char *letters[3] = {"X", "Y", "Z"};
        // 与渲染器轴线同色，放大亮度保证深色地面上可读。
        const ImU32 colors[3] = {
            IM_COL32(235, 90, 90, 255),
            IM_COL32(110, 220, 120, 255),
            IM_COL32(120, 160, 255, 255)};

        ImDrawList *draw_list = ImGui::GetBackgroundDrawList();
        for (int axis = 0; axis < 3; ++axis)
        {
            const glm::vec4 clip = view_projection * glm::vec4(tips[axis], 1.0f);
            if (clip.w <= 0.0f)
                continue; // 端点在相机背后，投影无意义
            const glm::vec3 ndc = glm::vec3(clip) / clip.w;
            if (std::abs(ndc.x) > 1.0f || std::abs(ndc.y) > 1.0f || std::abs(ndc.z) > 1.0f)
                continue; // 端点移出视口

            // NDC → 屏幕：x 向右、y 向下（与 GL 的 y 轴对称）。
            const ImVec2 pos((ndc.x * 0.5f + 0.5f) * screen_size.x,
                             (1.0f - (ndc.y * 0.5f + 0.5f)) * screen_size.y);
            // 沿端点外移半行，避免字母压在轴线上（偏移量同样是逻辑像素）。
            const ImVec2 text_pos(pos.x + 3.0f, pos.y - ImGui::GetFontSize() * 0.5f);
            draw_list->AddText(
                ImGui::GetFont(), ImGui::GetFontSize(), text_pos, colors[axis], letters[axis]);
        }
    }

    void UiLayer::endFrame()
    {
        ImGui::Render();                                        // 核心产出 ImDrawData
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData()); // 后端画到默认帧缓冲
    }
}