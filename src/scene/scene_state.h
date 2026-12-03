#pragma once

#include <string>
#include <unordered_map>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
namespace urdf_renderer::scene
{
    // 相机视角参数状态
    struct OrbitCamera
    {
        glm::vec3 target{0.0f, 0.0f, 0.5f}; // 环绕中心
        float distance = 4.0f;              // 到目标的距离
        float yaw = -56.3f;                 // 方位角（度）
        float pitch = 30.0f;                // 仰角（度），限制在 (-89, 89)
    };

    // 运行期可变状态，与只读的 RobotModel 分开存放。
    // 只放当前确定要用的字段，后续随功能增加，不预建空框架。
    struct SceneState
    {
        // 关节配置 q，按关节名索引。
        // 单位与 URDF 一致：revolute / continuous 为弧度，prismatic 为米。
        std::unordered_map<std::string, double> jointPositions;

        // 显示开关
        bool showVisual{true};
        bool showCollision{false};
        bool showAxes{true};
        bool showGrid{true};

        // 地面网格的高度（世界 z）；加载模型时取其 visual 包围盒最低点。
        float groundZ{0.0f};

        OrbitCamera camera;

        // 光照（世界空间 Blinn-Phong）；方向用球坐标描述，渲染时换算成单位向量。
        float lightAzimuth{-150.0f}; // 度：光源方位角
        float lightElevation{55.0f}; // 度：光源仰角（-89 ~ 89）
        float lightIntensity{1.0f};  // 方向光强度
        float ambient{0.25f};        // 环境光比例，保证背光面不纯黑
        float specular{0.3f};        // 高光强度
        float shininess{32.0f};      // 高光锐度（Blinn-Phong 指数）
    };

    // 世界坐标轴长度（米）。渲染器画轴、界面层给轴端贴 X/Y/Z 字母，共用同一长度。
    inline constexpr float kAxisLength = 1.0f;

    // Z-up 球坐标 → 世界坐标
    inline glm::vec3 orbitEye(const urdf_renderer::scene::OrbitCamera &c)
    {
        const float y = glm::radians(c.yaw);
        const float p = glm::radians(c.pitch);
        return c.target + c.distance * glm::vec3(
                                           std::cos(p) * std::cos(y),
                                           std::cos(p) * std::sin(y),
                                           std::sin(p));
    }

    // 相机投影参数：渲染器画 3D 场景、界面层把轴端点贴到屏幕，两边必须完全一致。
    inline constexpr float kFovDegrees = 45.0f;
    inline constexpr float kNearPlane = 0.01f;
    inline constexpr float kFarPlane = 500.0f; // 需大于相机最大距离 100m

    inline glm::mat4 viewMatrix(const OrbitCamera &camera)
    {
        return glm::lookAt(orbitEye(camera), camera.target, glm::vec3(0.0f, 0.0f, 1.0f));
    }

    // aspect <= 0（窗口最小化）时按 1 处理，避免投影矩阵出现除零或 NaN。
    inline glm::mat4 projectionMatrix(float aspect)
    {
        const float safeAspect = aspect > 0.0f ? aspect : 1.0f;
        return glm::perspective(glm::radians(kFovDegrees), safeAspect, kNearPlane, kFarPlane);
    }
}
