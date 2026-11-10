#pragma once

#include "diagnostic/Diagnostic.h"
#include "model/RobotModel.h"

#include <vector>

namespace urdf_renderer::core
{
    bool validate(const RobotModel &robot, std::vector<Diagnostic> &diagnostics);
}
