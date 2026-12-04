#pragma once

#include "model/RobotModel.h"
#include "scene_state.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// 只在实现里用：头文件不暴露 io 的类型，避免 render 的消费者被迫依赖 urdf_io。
namespace urdf_renderer::io
{
    class ResourceManager;
    struct MeshData;
}

namespace urdf_renderer::render
{
    class Renderer
    {
    public:
        // 资源由 App 持有并注入；Renderer 只借用，不负责加载器的生命周期。
        explicit Renderer(io::ResourceManager &resources);
        ~Renderer();

        // world_transforms：link 名 → T_world(link)，由 core::kinematics 算好，Renderer 只消费。
        void draw(const core::RobotModel &model,
                  const scene::SceneState &state,
                  const std::unordered_map<std::string, glm::dmat4> &world_transforms);

        // 在 swapBuffers() 之前调用：读取当前帧缓冲（后缓冲）的 RGBA8 像素，原点左下。
        // width/height 应与当前视口一致；读取失败返回空 vector。
        std::vector<std::uint8_t> captureBackbuffer(int width, int height) const;

    private:
        // 一组网格的 GPU 资源；Box / Sphere / Cylinder 各持有一份单位尺寸网格。
        struct MeshBuffers
        {
            unsigned int vao{0};
            unsigned int vbo{0};
            unsigned int ebo{0}; // 仅文件网格有索引；程序化网格为 0
            int vertexCount{0};  // 顶点数，供 glDrawArrays 使用
            int indexCount{0};   // 索引数，>0 时用 glDrawElements
        };

        struct TextureBuffers
        {
            unsigned int id{0};
            int width{0};
            int height{0};
        };

        void createShaderProgram();     // 实体几何的着色器（编译 + 链接 + 取 uniform 位置）
        void createGridShaderProgram(); // 背景网格的独立着色器
        void createAxesShaderProgram(); // 世界坐标轴的无光照线段着色器
        void createBoxMesh();           // 单位立方体：边长 1，中心在原点
        void createSphereMesh();        // 单位球：半径 1，中心在原点
        void createCylinderMesh();      // 单位圆柱：半径 1、高 1，轴向 Z

        const MeshBuffers *createMesh(const std::filesystem::path &resolvedPath);

        void createGridMesh(); // z=0 的地面 quad，实际图案由片元着色器生成
        void createAxesMesh(); // 原点出发的 X/Y/Z 三根轴线（GL_LINES）

        const TextureBuffers *createTexture(const std::filesystem::path &resolvedPath); //visual的texture材质

        // 顶点格式固定为 position(3) + normal(3) + uv(2)，上传后生成 VAO/VBO。
        void uploadMesh(const std::vector<float> &vertices, MeshBuffers &mesh);
        // 文件网格带索引，额外生成 EBO；顶点布局与 uploadMesh 相同。
        void uploadIndexedMesh(const io::MeshData &data, MeshBuffers &mesh);
        // 绑定 VAO 与 VBO 后声明 8 float 顶点布局，两类上传共用。
        void configureVertexLayout();

        // 网格与实体分开绘制：先铺地面，再画机器人，深度测试保证遮挡关系。
        // ground_z：地面在世界坐标中的 z 高度（跟随模型包围盒最低点）。
        void drawGrid(const glm::mat4 &view, const glm::mat4 &projection,
                      const glm::vec3 &camera_pos, float ground_z);

        // 世界坐标轴：原点出发的红(X)/绿(Y)/蓝(Z) 线段。
        void drawAxes(const glm::mat4 &view, const glm::mat4 &projection);

        // 实体绘制：光照 uniform 只设一次，然后按 link → visual 逐个提交。
        void setLightingUniforms(const scene::SceneState &state, const glm::vec3 &eye);
        void drawRobot(const core::RobotModel &model,
                       const std::unordered_map<std::string, glm::dmat4> &world_transforms);
        void drawVisual(const core::Visual &visual, const glm::dmat4 &T_world_link);

        unsigned int program_{0};
        unsigned int gridProgram_{0};
        unsigned int axesProgram_{0};
        MeshBuffers boxMesh_;
        MeshBuffers sphereMesh_;
        MeshBuffers cylinderMesh_;
        MeshBuffers gridMesh_;
        MeshBuffers axesMesh_;

        io::ResourceManager &resources_;
        std::unordered_map<std::string, std::unique_ptr<MeshBuffers>> meshCache_;
        std::unordered_map<std::string, std::unique_ptr<TextureBuffers>> textureCache_;

        int uModel_{-1};
        int uView_{-1};
        int uProjection_{-1};
        int uColor_{-1};
        // Blinn-Phong：世界空间光照参数
        int uNormalMatrix_{-1};
        int uViewPos_{-1};
        int uLightDir_{-1};
        int uLightIntensity_{-1};
        int uAmbient_{-1};
        int uSpecular_{-1};
        int uShininess_{-1};
        // 纹理采样：uTexture_ 固定指向纹理单元 0，uHasTexture_ 决定片元着色器是否采样。
        int uTexture_{-1};
        int uHasTexture_{-1};

        // 地面网格线渲染需要的参数
        int gModel_{-1};
        int gView_{-1};
        int gProjection_{-1};
        int gCameraPos_{-1};
        int gColorBg_{-1};
        int gColorFine_{-1};
        int gColorCoarse_{-1};
        int gFadeStart_{-1};
        int gFadeEnd_{-1};

        // 坐标轴的坐标变换矩阵和颜色属性
        int aModel_{-1};
        int aView_{-1};
        int aProjection_{-1};
        int aColor_{-1};
    };
}
