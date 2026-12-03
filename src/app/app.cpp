#include "app.h"
#include "ui_layer.h"
#include "render.h"
#include "window.h"
#include "kinematics/Transform.h"
#include "Log.h"
#include "diagnostic/Diagnostic.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    namespace core = urdf_renderer::core;
    spdlog::level::level_enum toLogLevel(const core::Severity &severity)
    {
        switch (severity)
        {
        case core::Severity::Info:
            return spdlog::level::info;
        case core::Severity::Warning:
            return spdlog::level::warn;
        case core::Severity::Error:
            return spdlog::level::err;
        }
        return spdlog::level::info;
    }
    std::string_view to_string(const core::Severity &s)
    {
        switch (s)
        {
        case core::Severity::Info:
            return "Info";
        case core::Severity::Warning:
            return "Warning";
        case core::Severity::Error:
            return "Error";
        }
        return "Unknown";
    }
    void logDiagnostics(const std::vector<core::Diagnostic> &diagnostics)
    {
        for (const auto &d : diagnostics)
        {
            spdlog::log(toLogLevel(d.severity), "severity:{},code:{},element:{},line:{},message:{}",
                        to_string(d.severity), d.code, d.element, d.line, d.message);
        }
    }

    // 所有 visual 世界包围盒的最低点，作为地面网格高度。
    // 几何体以自身 origin 为中心，旋转后最低点各不相同，这里逐类型求精确值；
    // <mesh> 的尺寸要解析模型文件才知道，这一层拿不到 MeshData，暂不参与包围盒。
    // 无 visual 时返回 0。
    double computeGroundZ(const core::RobotModel &model,
                          const std::unordered_map<std::string, glm::dmat4> &world)
    {
        double min_z = std::numeric_limits<double>::infinity();

        for (const auto &[link_name, link] : model.links)
        {
            const auto it = world.find(link_name);
            if (it == world.end())
                continue;

            for (const core::Visual &visual : link.visuals)
            {
                const glm::dmat4 T = it->second * core::kinematics::originToT(visual.origin);
                const double center_z = (T * glm::dvec4(0.0, 0.0, 0.0, 1.0)).z;

                switch (core::getGeometryType(visual.geometry))
                {
                case core::Geomtype::Box:
                {
                    // 旋转后的 AABB：变换 8 个角点取最小 z。
                    const glm::dvec3 half =
                        std::get<core::BoxGeometry>(visual.geometry.shape).size * 0.5;
                    for (int ix : {-1, 1})
                        for (int iy : {-1, 1})
                            for (int iz : {-1, 1})
                            {
                                const double z = (T * glm::dvec4(half.x * ix, half.y * iy,
                                                                 half.z * iz, 1.0))
                                                     .z;
                                min_z = std::min(min_z, z);
                            }
                    break;
                }
                case core::Geomtype::Sphere:
                {
                    // 球旋转不变，最低点 = 球心 z − 半径。
                    const double r = std::get<core::SphereGeometry>(visual.geometry.shape).radius;
                    min_z = std::min(min_z, center_z - r);
                    break;
                }
                case core::Geomtype::Cylinder:
                {
                    // 圆柱轴向为局部 Z：最低点 = 轴心 z − r·|Z 轴水平分量| − |Z 轴 z 分量|·L/2。
                    const auto &cyl = std::get<core::CylinderGeometry>(visual.geometry.shape);
                    const glm::dmat3 R(T);
                    const double horizontal = std::hypot(R[2][0], R[2][1]);
                    min_z = std::min(min_z, center_z - cyl.radius * horizontal -
                                                std::abs(R[2][2]) * cyl.length * 0.5);
                    break;
                }
                case core::Geomtype::Mesh:
                    // 见函数头注释：文件网格暂不参与包围盒，地面可能与其相交。
                    continue;
                }
            }
        }

        return std::isfinite(min_z) ? min_z : 0.0;
    }

    void setStartModel(core::RobotModel &model_, urdf_renderer::scene::SceneState &state_)
    {
        // 临时调试模型：不读 URDF 文件，用于验证 FK → 世界位姿 → GPU 绘制的整条链路。
        // 默认的启动模型
        model_.name = "debug";
        model_.root_link = "base";

        core::Link base;
        base.name = "base";

        core::Visual visual;
        visual.name = "box";
        visual.origin.xyz = glm::dvec3(0.0, 0.0, 0.15); // 抬高半高，底面贴地
        visual.geometry.shape = core::BoxGeometry{glm::dvec3(1.0, 0.5, 0.3)};
        visual.material.color = core::Color{glm::dvec4(0.90, 0.45, 0.20, 1.0)};
        base.visuals.push_back(visual);

        model_.links.emplace("base", base);

        state_.groundZ = static_cast<float>(computeGroundZ(
            model_, core::kinematics::computeWorldTransforms(model_, state_.jointPositions)));
    }

}
namespace urdf_renderer::app
{

    App::App()
    {
        setStartModel(this->model_, this->state_);
    }
    void App::loadModel(const std::filesystem::path &path)
    {
        spdlog::info("加载 URDF: {}", path.string());

        core::ParseResult result = parser_.parseFile(path);
        logDiagnostics(result.diagnostics); // 成功时的 warning 也一并记录

        // 失败时不动 model_，继续显示上一次加载成功的模型。
        lastLoad_ = ui::LoadReport{path, result.ok(), std::move(result.diagnostics)};
        if (!result.ok())
            return;

        model_ = std::move(*result.robot);
        state_.jointPositions.clear();

        // 地面网格贴到新模型的最低点；按零位形算一次，不随关节动画跳动。
        state_.groundZ = static_cast<float>(computeGroundZ(
            model_, core::kinematics::computeWorldTransforms(model_, state_.jointPositions)));

        // 按几何类型统计 visual，便于判断模型是否真的被画出来。
        std::size_t boxVisuals = 0;
        std::size_t sphereVisuals = 0;
        std::size_t cylinderVisuals = 0;
        std::size_t meshVisuals = 0;
        for (const auto &entry : model_.links)
        {
            for (const auto &visual : entry.second.visuals)
            {
                switch (core::getGeometryType(visual.geometry))
                {
                case core::Geomtype::Box:
                    ++boxVisuals;
                    break;
                case core::Geomtype::Sphere:
                    ++sphereVisuals;
                    break;
                case core::Geomtype::Cylinder:
                    ++cylinderVisuals;
                    break;
                case core::Geomtype::Mesh:
                    ++meshVisuals;
                    break;
                }
            }
        }
        spdlog::info("模型 {} 加载成功: links={}, joints={}, visuals box={} sphere={} cylinder={} mesh={}",
                     model_.name, model_.links.size(), model_.joints.size(), boxVisuals,
                     sphereVisuals, cylinderVisuals, meshVisuals);
    }
    int App::run()
    {
        while (!window_.shouldClose())
        {
            window_.pollEvents(); // 先处理输入与系统事件

            // 先消费上一帧 UI 发出的加载请求，再统一算本帧世界位姿。
            if (auto path = uiLayer_.takeUrdfRequest())
            {
                loadModel(*path);
            }

            if (uiLayer_.takeCloseRequest())
            {
                window_.requestClose();
            }

            const std::unordered_map<std::string, glm::dmat4> world =
                core::kinematics::computeWorldTransforms(model_, state_.jointPositions);

            uiLayer_.beginFrame();                 // ImGui 开始收集控件
            uiLayer_.updateCameraInput(state_);    // 先处理拖拽，本帧就用新视角
            renderer_.draw(model_, state_, world); // 先画 3D 场景（清屏、投影、着色）
            uiLayer_.draw(model_, state_, lastLoad_); // 构建面板，修改 state_
            uiLayer_.endFrame();
            window_.swapBuffers(); // 最后呈现
        }
        return 0;
    }
}