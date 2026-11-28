#pragma once

#include "model/RobotModel.h"
#include "scene_state.h"

#include <glm/glm.hpp>

#include <string>
#include <unordered_map>
#include <vector>

namespace urdf_renderer::render
{
    class Renderer
    {
    public:
        Renderer();
        ~Renderer();

        // world_transforms：link 名 → T_world(link)，由 core::kinematics 算好，Renderer 只消费。
        void draw(const core::RobotModel &model,
                  const scene::SceneState &state,
                  const std::unordered_map<std::string, glm::dmat4> &world_transforms);

    private:
        // 一组网格的 GPU 资源；Box / Sphere / Cylinder 各持有一份单位尺寸网格。
        struct MeshBuffers
        {
            unsigned int vao{0};
            unsigned int vbo{0};
            int vertexCount{0}; // 顶点数，供 glDrawArrays 使用
        };

        void createShaderProgram();     // 实体几何的着色器（编译 + 链接 + 取 uniform 位置）
        void createGridShaderProgram(); // 背景网格的独立着色器
        void createAxesShaderProgram(); // 世界坐标轴的无光照线段着色器
        void createBoxMesh();           // 单位立方体：边长 1，中心在原点
        void createSphereMesh();        // 单位球：半径 1，中心在原点
        void createCylinderMesh();      // 单位圆柱：半径 1、高 1，轴向 Z
        void createMesh();              // 预留：<mesh> 需要网格文件加载
        void createGridMesh();          // z=0 的地面 quad，实际图案由片元着色器生成
        void createAxesMesh();          // 原点出发的 X/Y/Z 三根轴线（GL_LINES）

        // 顶点格式固定为 position(3) + normal(3) + uv(2)，上传后生成 VAO/VBO。
        void uploadMesh(const std::vector<float> &vertices, MeshBuffers &mesh);

        // 网格与实体分开绘制：先铺地面，再画机器人，深度测试保证遮挡关系。
        // ground_z：地面在世界坐标中的 z 高度（跟随模型包围盒最低点）。
        void drawGrid(const glm::mat4 &view, const glm::mat4 &projection,
                      const glm::vec3 &camera_pos, float ground_z);

        // 世界坐标轴：原点出发的红(X)/绿(Y)/蓝(Z) 线段。
        void drawAxes(const glm::mat4 &view, const glm::mat4 &projection);

        unsigned int program_{0};
        unsigned int gridProgram_{0};
        unsigned int axesProgram_{0};
        MeshBuffers boxMesh_;
        MeshBuffers sphereMesh_;
        MeshBuffers cylinderMesh_;
        MeshBuffers gridMesh_;
        MeshBuffers axesMesh_;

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
        
        //地面网格线渲染需要的参数
        int gModel_{-1};
        int gView_{-1};
        int gProjection_{-1};
        int gCameraPos_{-1};
        int gColorBg_{-1};
        int gColorFine_{-1};
        int gColorCoarse_{-1};
        int gFadeStart_{-1};
        int gFadeEnd_{-1};

        //坐标轴的坐标变换矩阵和颜色属性
        int aModel_{-1};
        int aView_{-1};
        int aProjection_{-1};
        int aColor_{-1};
    };
}