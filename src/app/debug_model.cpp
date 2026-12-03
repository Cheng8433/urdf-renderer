#include "debug_model.h"

namespace urdf_renderer::app
{
    core::RobotModel makeDebugModel()
    {
        core::RobotModel model;
        model.name = "debug";
        model.root_link = "base";

        core::Link base;
        base.name = "base";

        core::Visual visual;
        visual.name = "box";
        visual.origin.xyz = glm::dvec3(0.0, 0.0, 0.15); // 抬高半高，底面贴地
        visual.geometry.shape = core::BoxGeometry{glm::dvec3(1.0, 0.5, 0.3)};
        visual.material.color = core::Color{glm::dvec4(0.90, 0.45, 0.20, 1.0)};
        base.visuals.push_back(visual);

        model.links.emplace("base", base);
        return model;
    }
}
