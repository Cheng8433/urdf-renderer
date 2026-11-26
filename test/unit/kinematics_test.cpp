#include "kinematics/Transform.h"
#include "model/RobotModel.h"
#include "parser/UrdfParser.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace urdf_renderer::core::kinematics
{
    namespace
    {
        constexpr double kPi = std::numbers::pi;

        RobotModel parseOrThrow(const std::string &xml)
        {
            const ParseResult result = UrdfParser{}.parseString(xml);
            if (!result.ok() || !result.robot.has_value())
            {
                std::string message = "测试模型解析失败:";
                for (const Diagnostic &diagnostic : result.diagnostics)
                    message += "\n  " + diagnostic.code + " " + diagnostic.message;
                throw std::runtime_error(message);
            }
            return *result.robot;
        }

        // 测试侧独立实现的固定轴旋转矩阵，不复用被测代码，避免"用自己验证自己"。
        // 注意 glm::dmat3 的 9 个标量按列填充，下面按列写。
        glm::dmat3 Rx(double roll)
        {
            const double c = std::cos(roll), s = std::sin(roll);
            return glm::dmat3(1, 0, 0,
                              0, c, s,
                              0, -s, c);
        }

        glm::dmat3 Ry(double pitch)
        {
            const double c = std::cos(pitch), s = std::sin(pitch);
            return glm::dmat3(c, 0, -s,
                              0, 1, 0,
                              s, 0, c);
        }

        glm::dmat3 Rz(double yaw)
        {
            const double c = std::cos(yaw), s = std::sin(yaw);
            return glm::dmat3(c, s, 0,
                              -s, c, 0,
                              0, 0, 1);
        }

        void expectMat3Near(const glm::dmat3 &actual, const glm::dmat3 &expected, double tol)
        {
            for (int col = 0; col < 3; ++col)
                for (int row = 0; row < 3; ++row)
                    EXPECT_NEAR(actual[col][row], expected[col][row], tol)
                        << "列 " << col << " 行 " << row;
        }

        void expectVecNear(const glm::dvec3 &actual, const glm::dvec3 &expected, double tol)
        {
            for (int i = 0; i < 3; ++i)
                EXPECT_NEAR(actual[i], expected[i], tol) << "分量 " << i;
        }

        const std::string kTwoLinkPlanar = R"(
<robot name="planar">
  <link name="base"/>
  <link name="l1"/>
  <link name="l2"/>
  <joint name="j1" type="revolute">
    <parent link="base"/><child link="l1"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
  <joint name="j2" type="revolute">
    <parent link="l1"/><child link="l2"/>
    <origin xyz="1 0 0"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
</robot>)";

        const std::string kThreeRevoluteChain = R"(
<robot name="chain">
  <link name="base"/>
  <link name="l1"/>
  <link name="l2"/>
  <link name="l3"/>
  <joint name="j1" type="revolute">
    <parent link="base"/><child link="l1"/>
    <origin xyz="0.1 -0.2 0.3" rpy="0.3 -0.2 0.1"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
  <joint name="j2" type="revolute">
    <parent link="l1"/><child link="l2"/>
    <origin xyz="0.4 0.1 0" rpy="0 0.5 0"/>
    <axis xyz="1 0.3 0.2"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
  <joint name="j3" type="revolute">
    <parent link="l2"/><child link="l3"/>
    <origin xyz="0 0.2 0.1" rpy="0.2 0 -0.4"/>
    <axis xyz="-0.2 0.1 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
</robot>)";
    }

    // ---------------------------------------------------------------- rpy

    TEST(Rpy, IdentityIsIdentityMatrix)
    {
        expectMat3Near(rpy_to_R(0, 0, 0), glm::dmat3(1.0), 1e-15);
    }

    TEST(Rpy, RotatesSingleAxesByNinetyDegrees)
    {
        // roll +90°：y → z，z → -y
        expectVecNear(rpy_to_R(kPi / 2, 0, 0) * glm::dvec3(0, 1, 0), {0, 0, 1}, 1e-12);
        expectVecNear(rpy_to_R(kPi / 2, 0, 0) * glm::dvec3(0, 0, 1), {0, -1, 0}, 1e-12);
        // pitch +90°：x → -z，z → x
        expectVecNear(rpy_to_R(0, kPi / 2, 0) * glm::dvec3(1, 0, 0), {0, 0, -1}, 1e-12);
        expectVecNear(rpy_to_R(0, kPi / 2, 0) * glm::dvec3(0, 0, 1), {1, 0, 0}, 1e-12);
        // yaw +90°：x → y，y → -x
        expectVecNear(rpy_to_R(0, 0, kPi / 2) * glm::dvec3(1, 0, 0), {0, 1, 0}, 1e-12);
        expectVecNear(rpy_to_R(0, 0, kPi / 2) * glm::dvec3(0, 1, 0), {-1, 0, 0}, 1e-12);
    }

    TEST(Rpy, UsesFixedAxisXyzOrder)
    {
        // URDF 约定：R = Rz(yaw)·Ry(pitch)·Rx(roll)，固定轴 X→Y→Z。
        const std::vector<glm::dvec3> angles{
            {0.3, -0.7, 1.1}, {kPi / 2, kPi / 3, -kPi / 4}, {-0.2, 0.9, 2.4}};
        for (const glm::dvec3 &rpy : angles)
        {
            SCOPED_TRACE(testing::Message() << "rpy = " << rpy.x << ", " << rpy.y << ", " << rpy.z);
            const glm::dmat3 expected = Rz(rpy.z) * Ry(rpy.y) * Rx(rpy.x);
            expectMat3Near(rpy_to_R(rpy.x, rpy.y, rpy.z), expected, 1e-12);

            // 顺序写反（Rx·Ry·Rz）在三个角都非零时应得到不同结果。
            const glm::dmat3 reversed = Rx(rpy.x) * Ry(rpy.y) * Rz(rpy.z);
            double max_diff = 0.0;
            for (int col = 0; col < 3; ++col)
                for (int row = 0; row < 3; ++row)
                    max_diff = std::max(max_diff, std::abs(expected[col][row] - reversed[col][row]));
            EXPECT_GT(max_diff, 1e-3);
        }
    }

    TEST(Rpy, IsOrthonormal)
    {
        const std::vector<glm::dvec3> angles{
            {0, 0, 0}, {0.4, -1.2, 2.7}, {-2.0, 0.3, 0.8}};
        for (const glm::dvec3 &rpy : angles)
        {
            SCOPED_TRACE(testing::Message() << "rpy = " << rpy.x << ", " << rpy.y << ", " << rpy.z);
            const glm::dmat3 R = rpy_to_R(rpy.x, rpy.y, rpy.z);
            expectMat3Near(glm::transpose(R) * R, glm::dmat3(1.0), 1e-12);
            EXPECT_NEAR(glm::determinant(R), 1.0, 1e-12);
        }
    }

    TEST(OriginToT, ComposesRotationAndTranslation)
    {
        Origin origin;
        origin.xyz = glm::dvec3(1, 2, 3);
        origin.rpy = glm::dvec3(0, 0, kPi / 2);
        const glm::dmat4 T = originToT(origin);

        // Rz(90°)·(1,0,0) = (0,1,0)，再加平移 (1,2,3)。
        expectVecNear(transform_point(T, {1, 0, 0}), {1, 3, 3}, 1e-12);
        expectVecNear(glm::dvec3(T[3]), {1, 2, 3}, 1e-15);
        expectVecNear(glm::dvec3(T[0]), {0, 1, 0}, 1e-12);
    }

    // ------------------------------------------------------- 正向运动学

    TEST(ForwardKinematics, SingleRevoluteRotatesChild)
    {
        const RobotModel model = parseOrThrow(R"(
<robot name="hinge">
  <link name="base"/>
  <link name="arm"/>
  <joint name="j" type="revolute">
    <parent link="base"/><child link="arm"/>
    <origin xyz="1 0 0"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
</robot>)");

        const auto world = computeWorldTransforms(model, {{"j", kPi / 2}});
        ASSERT_EQ(world.size(), 2u);
        expectVecNear(glm::dvec3(world.at("base")[3]), {0, 0, 0}, 1e-15);
        // 旋转不移动 child 原点，但会旋转 child 坐标系。
        expectVecNear(glm::dvec3(world.at("arm")[3]), {1, 0, 0}, 1e-12);
        expectVecNear(transform_point(world.at("arm"), {1, 0, 0}), {1, 1, 0}, 1e-12);
    }

    TEST(ForwardKinematics, TwoLinkPlanarArmMatchesClosedForm)
    {
        const RobotModel model = parseOrThrow(kTwoLinkPlanar);

        const std::vector<std::pair<double, double>> configs{
            {0.0, 0.0}, {kPi / 2, 0.0}, {0.0, kPi / 2}, {0.7, -1.1}};
        for (const auto &[q1, q2] : configs)
        {
            SCOPED_TRACE(testing::Message() << "q1 = " << q1 << ", q2 = " << q2);
            const auto world = computeWorldTransforms(model, {{"j1", q1}, {"j2", q2}});

            const glm::dvec3 elbow(std::cos(q1), std::sin(q1), 0.0);
            expectVecNear(glm::dvec3(world.at("l2")[3]), elbow, 1e-9);

            const glm::dvec3 tip(
                std::cos(q1) + std::cos(q1 + q2),
                std::sin(q1) + std::sin(q1 + q2),
                0.0);
            expectVecNear(transform_point(world.at("l2"), {1, 0, 0}), tip, 1e-9);
        }
    }

    TEST(ForwardKinematics, PrismaticTranslatesAlongNormalizedAxis)
    {
        const RobotModel model = parseOrThrow(R"(
<robot name="slider">
  <link name="base"/>
  <link name="slider"/>
  <joint name="j" type="prismatic">
    <parent link="base"/><child link="slider"/>
    <origin xyz="1 0 0"/>
    <axis xyz="0 0 2"/>
    <limit lower="-1" upper="1" effort="1" velocity="1"/>
  </joint>
</robot>)");

        const auto world = computeWorldTransforms(model, {{"j", 0.25}});
        // axis 会在关节运动矩阵里归一化，2 倍长度不应放大位移。
        expectVecNear(glm::dvec3(world.at("slider")[3]), {1, 0, 0.25}, 1e-12);
        expectMat3Near(glm::dmat3(world.at("slider")), glm::dmat3(1.0), 1e-15);
    }

    TEST(ForwardKinematics, JointOriginRpyAppliesBeforeMotion)
    {
        const RobotModel model = parseOrThrow(R"(
<robot name="offset">
  <link name="base"/>
  <link name="child"/>
  <joint name="j" type="revolute">
    <parent link="base"/><child link="child"/>
    <origin xyz="2 0 0" rpy="0 0 1.5707963267948966"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
</robot>)");

        const auto world = computeWorldTransforms(model, {{"j", kPi / 2}});
        // T_child = T_origin · Rz(90°) = Rz(180°)，原点仍在 (2,0,0)。
        expectVecNear(glm::dvec3(world.at("child")[3]), {2, 0, 0}, 1e-12);
        expectVecNear(transform_point(world.at("child"), {1, 0, 0}), {1, 0, 0}, 1e-12);
    }

    TEST(ForwardKinematics, FixedJointIgnoresJointValue)
    {
        const RobotModel model = parseOrThrow(R"(
<robot name="fixed">
  <link name="base"/>
  <link name="child"/>
  <joint name="j" type="fixed">
    <parent link="base"/><child link="child"/>
    <origin xyz="0 1 0"/>
  </joint>
</robot>)");

        const auto world = computeWorldTransforms(model, {{"j", 1.0}});
        expectVecNear(glm::dvec3(world.at("child")[3]), {0, 1, 0}, 1e-15);
        expectVecNear(transform_point(world.at("child"), {1, 0, 0}), {1, 1, 0}, 1e-15);
    }

    TEST(ForwardKinematics, MissingJointValueDefaultsToZero)
    {
        const RobotModel model = parseOrThrow(kTwoLinkPlanar);
        const auto world = computeWorldTransforms(model, {});
        expectVecNear(glm::dvec3(world.at("l2")[3]), {1, 0, 0}, 1e-12);
        expectVecNear(transform_point(world.at("l2"), {1, 0, 0}), {2, 0, 0}, 1e-12);
    }

    TEST(ForwardKinematics, EmptyRootReturnsEmptyMap)
    {
        const RobotModel model;
        EXPECT_TRUE(computeWorldTransforms(model, {}).empty());
        EXPECT_TRUE(computeWorldTransforms(model, {{"j", 1.0}}).empty());
    }

    // ------------------------------------------------------------- mimic

    TEST(Mimic, JointValueFollowsMultiplierAndOffset)
    {
        const RobotModel model = parseOrThrow(R"(
<robot name="mimic">
  <link name="base"/>
  <link name="a"/>
  <link name="b"/>
  <joint name="j" type="revolute">
    <parent link="base"/><child link="a"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
  <joint name="m" type="revolute">
    <parent link="base"/><child link="b"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
    <mimic joint="j" multiplier="2" offset="0.1"/>
  </joint>
</robot>)");

        const std::unordered_map<std::string, double> q{{"j", 0.5}};
        EXPECT_NEAR(jointValue(model, "m", q), 1.1, 1e-12);

        // 即使显式给 mimic 关节赋值，也以主关节推导为准。
        const auto world = computeWorldTransforms(model, {{"j", 0.5}, {"m", 9.9}});
        expectVecNear(transform_point(world.at("b"), {1, 0, 0}),
                      {std::cos(1.1), std::sin(1.1), 0}, 1e-12);
    }

    TEST(Mimic, MultiHopChainAccumulates)
    {
        const RobotModel model = parseOrThrow(R"(
<robot name="mimic_chain">
  <link name="base"/>
  <link name="a"/>
  <link name="b"/>
  <link name="c"/>
  <joint name="j" type="revolute">
    <parent link="base"/><child link="a"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
  </joint>
  <joint name="m1" type="revolute">
    <parent link="base"/><child link="b"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
    <mimic joint="j" multiplier="2" offset="0"/>
  </joint>
  <joint name="m2" type="revolute">
    <parent link="base"/><child link="c"/>
    <axis xyz="0 0 1"/>
    <limit lower="-3.14" upper="3.14" effort="1" velocity="1"/>
    <mimic joint="m1" multiplier="2" offset="0.5"/>
  </joint>
</robot>)");

        // m2 = 2·m1 + 0.5 = 2·(2·q) + 0.5
        EXPECT_NEAR(jointValue(model, "m2", {{"j", 0.5}}), 2.5, 1e-12);
    }

    TEST(Mimic, CycleThrows)
    {
        // 解析器会断开畸形 mimic 环，这里直接构造模型验证运动学层的兜底。
        RobotModel model;
        model.name = "cycle";
        model.root_link = "base";
        model.links["base"] = Link{.name = "base"};
        model.links["a"] = Link{.name = "a"};
        model.links["b"] = Link{.name = "b"};

        Joint ja;
        ja.name = "ja";
        ja.type = JointType::Revolute;
        ja.parent_link = "base";
        ja.child_link = "a";
        ja.axis.xyz = glm::dvec3(0, 0, 1);
        ja.mimic = Mimic{.joint = "jb", .multiplier = 1.0, .offset = 0.0};

        Joint jb = ja;
        jb.name = "jb";
        jb.parent_link = "a";
        jb.child_link = "b";
        jb.mimic = Mimic{.joint = "ja", .multiplier = 1.0, .offset = 0.0};

        model.joints["ja"] = ja;
        model.joints["jb"] = jb;
        model.child_joint_names["base"] = {"ja"};
        model.child_joint_names["a"] = {"jb"};

        EXPECT_THROW(computeWorldTransforms(model, {}), std::invalid_argument);
    }

    // ------------------------------------------------- 刚体保距不变量

    TEST(RigidInvariant, LinkTransformsAreRigid)
    {
        // 刚体变换保距：同一 link 上两点的世界距离与关节构型无关。
        // 注意"任意两连杆原点"并不保距——跨级连杆会随关节转动而改变相对距离；
        // 只有同一连杆上的点（以及 revolute 相邻连杆的原点）才是不变量。
        const RobotModel model = parseOrThrow(kThreeRevoluteChain);
        const std::vector<std::string> links{"base", "l1", "l2", "l3"};

        const glm::dvec3 local_p(0.3, -0.2, 0.1);
        const glm::dvec3 local_q(1.0, 0.5, -0.4);
        const double local_distance = glm::length(local_q - local_p);

        // revolute 关节不移动 child 原点，因此相邻连杆原点距离应恒定。
        const std::vector<std::pair<std::string, std::string>> adjacent{
            {"base", "l1"}, {"l1", "l2"}, {"l2", "l3"}};
        const auto baseline = computeWorldTransforms(model, {});
        ASSERT_EQ(baseline.size(), links.size());

        std::mt19937 rng(20261122);
        std::uniform_real_distribution<double> angle(-kPi, kPi);

        for (int trial = 0; trial < 500; ++trial)
        {
            SCOPED_TRACE(testing::Message() << "trial = " << trial);
            const std::unordered_map<std::string, double> q{
                {"j1", angle(rng)}, {"j2", angle(rng)}, {"j3", angle(rng)}};
            const auto world = computeWorldTransforms(model, q);

            for (const std::string &link : links)
            {
                const glm::dmat4 &T = world.at(link);
                const glm::dmat3 R(T);
                expectMat3Near(glm::transpose(R) * R, glm::dmat3(1.0), 1e-12);
                EXPECT_NEAR(glm::determinant(R), 1.0, 1e-12);

                const double world_distance =
                    glm::length(transform_point(T, local_q) - transform_point(T, local_p));
                EXPECT_NEAR(world_distance, local_distance, 1e-9) << link;
            }

            for (const auto &[parent, child] : adjacent)
            {
                const double before =
                    glm::length(glm::dvec3(baseline.at(child)[3]) -
                                glm::dvec3(baseline.at(parent)[3]));
                const double after =
                    glm::length(glm::dvec3(world.at(child)[3]) -
                                glm::dvec3(world.at(parent)[3]));
                EXPECT_NEAR(after, before, 1e-9)
                    << parent << " ↔ " << child;
            }
        }
    }
}
