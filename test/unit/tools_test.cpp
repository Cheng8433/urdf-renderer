#include "tools.h"

#include <gtest/gtest.h>

namespace
{
    using namespace urdf_renderer::core;

    TEST(Tools, RpyToRIdentityAtZero)
    {
        const glm::mat3 R = tools::rpy_to_R(0.0f, 0.0f, 0.0f);
        EXPECT_EQ(R, glm::mat3(1.0f));
    }

    TEST(Tools, TransformPointAppliesTranslation)
    {
        const glm::mat4 T = tools::make_T(glm::mat3(1.0f), glm::vec3(1.0f, 2.0f, 3.0f));
        const glm::vec3 p = tools::transform_point(T, glm::vec3(0.0f));
        EXPECT_EQ(p, glm::vec3(1.0f, 2.0f, 3.0f));
    }

    // std::format 走的是 C++20 路径，MSVC / MinGW 都得编得过
    TEST(Tools, FmtRoundsSmallValuesToZero)
    {
        EXPECT_EQ(tools::fmt(0.00001f), "0.0000");
        EXPECT_EQ(tools::fmt(-0.00001f), "0.0000");
        EXPECT_EQ(tools::fmt(1.5f), "1.5000");
    }
}
