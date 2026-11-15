#pragma once

#include "model/RobotModel.h"
#include "scene_state.h"
namespace urdf_renderer::render
{
    class Renderer
    {
    public:
        Renderer();
        ~Renderer();
        void draw(const core::RobotModel &model, const scene::SceneState &state);
    };
}