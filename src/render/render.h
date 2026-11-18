#pragma once

#include "model/RobotModel.h"
#include "scene_state.h"

#include <glm/glm.hpp>

#include <string>
#include <unordered_map>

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
        void createShaderProgram(); // 编译 + 链接 + 取 uniform 位置
        void createBoxMesh();       // 建 VAO/VBO

        unsigned int program_{0};
        unsigned int vao_{0};
        unsigned int vbo_{0};

        int uModel_{-1};
        int uView_{-1};
        int uProjection_{-1};
        int uColor_{-1};
    };
}