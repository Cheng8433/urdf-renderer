#include "RobotModel.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace urdf_renderer::core
{
    namespace
    {
        class TempUrdfFile
        {
        public:
            explicit TempUrdfFile(const std::string &xml)
            {
                static unsigned counter = 0;
                path_ = std::filesystem::path(::testing::TempDir()) /
                        ("urdf_renderer_test_" + std::to_string(counter++) + ".urdf");

                std::ofstream out(path_, std::ios::binary);
                out << xml;
            }

            ~TempUrdfFile()
            {
                std::error_code ec;
                std::filesystem::remove(path_, ec);
            }

            TempUrdfFile(const TempUrdfFile &) = delete;
            TempUrdfFile &operator=(const TempUrdfFile &) = delete;

            const std::filesystem::path &path() const { return path_; }

        private:
            std::filesystem::path path_;
        };

        bool parseXml(const std::string &xml, RobotModel &model)
        {
            TempUrdfFile file(xml);
            return model.initByURDF(file.path());
        }

        std::string wrapRobot(const std::string &body)
        {
            return "<robot name=\"test\">" + body + "</robot>";
        }

        std::string withTwoLinks(const std::string &joint_xml)
        {
            return R"(<robot name="test"><link name="a"/><link name="b"/>)"
                   + joint_xml + "</robot>";
        }

        std::string withLinkBody(const std::string &body)
        {
            return wrapRobot(R"(<link name="base">)" + body + "</link>");
        }

        void expectParseFails(const std::string &xml)
        {
            SCOPED_TRACE(xml);
            RobotModel model;
            EXPECT_FALSE(parseXml(xml, model));
        }

    }

    TEST(RobotModel, ParsesMinimalRobot)
    {
        RobotModel model;
        ASSERT_TRUE(parseXml(R"(<robot name="minimal"><link name="base"/></robot>)", model));

        EXPECT_EQ(model.getName(), "minimal");
        ASSERT_NE(model.getRootLink(), nullptr);
        EXPECT_EQ(model.getRootLink()->name, "base");
        EXPECT_EQ(model.getLink("base"), model.getRootLink());
        EXPECT_EQ(model.getLink("missing"), nullptr);
        EXPECT_EQ(model.getJoint("missing"), nullptr);
    }

    TEST(RobotModel, RejectsMissingFile)
    {
        RobotModel model;
        const auto path = std::filesystem::path(::testing::TempDir()) / "urdf_renderer_no_such_file.urdf";
        EXPECT_FALSE(model.initByURDF(path));
    }

    TEST(RobotModel, RejectsMalformedXml)
    {
        expectParseFails(R"(<robot name="test"><link name="base">)");
    }

    TEST(RobotModel, RejectsRootThatIsNotRobot)
    {
        expectParseFails(R"(<model name="test"><link name="base"/></model>)");
    }

    TEST(RobotModel, RejectsRobotWithoutLinks)
    {
        expectParseFails(R"(<robot name="test"/>)");
    }

    TEST(RobotModel, AcceptsRobotWithoutName)
    {
        RobotModel model;
        ASSERT_TRUE(parseXml(R"(<robot><link name="base"/></robot>)", model));
        EXPECT_TRUE(model.getName().empty());
    }

    TEST(RobotModel, ParsesFullRobot)
    {
        const std::string xml = R"(
<robot name="arm">
  <link name="base">
    <inertial>
      <origin xyz="0 0 0.05" rpy="0 0 0"/>
      <mass value="2.5"/>
      <inertia ixx="0.1" ixy="0.02" ixz="0.03" iyy="0.2" iyz="0.04" izz="0.3"/>
    </inertial>
    <visual name="body">
      <origin xyz="0 0 0.1" rpy="0 0 0"/>
      <geometry><box size="1 2 3"/></geometry>
      <material name="steel"><color rgba="0.5 0.25 0.75 1"/></material>
    </visual>
    <visual name="logo">
      <geometry><mesh filename="package://pkg/logo.stl" scale="2 2 2"/></geometry>
    </visual>
    <collision name="body_collision">
      <geometry><cylinder radius="0.5" length="1.2"/></geometry>
    </collision>
  </link>
  <link name="l1">
    <visual><geometry><sphere radius="0.1"/></geometry></visual>
  </link>
  <link name="l2"/>
  <link name="tool"/>
  <joint name="j1" type="revolute">
    <parent link="base"/>
    <child link="l1"/>
    <origin xyz="0 0 0.5" rpy="0 0.1 0.2"/>
    <axis xyz="0 0 1"/>
    <limit lower="-1.5" upper="1.5" effort="10" velocity="2"/>
  </joint>
  <joint name="j2" type="prismatic">
    <parent link="l1"/>
    <child link="l2"/>
    <axis xyz="1 0 0"/>
    <limit lower="0" upper="0.4" effort="5" velocity="1"/>
  </joint>
  <joint name="j3" type="fixed">
    <parent link="l2"/>
    <child link="tool"/>
    <origin xyz="0 0 0.3"/>
  </joint>
</robot>)";

        RobotModel model;
        ASSERT_TRUE(parseXml(xml, model));
        EXPECT_EQ(model.getName(), "arm");

        const Link *base = model.getLink("base");
        ASSERT_NE(base, nullptr);
        EXPECT_EQ(model.getRootLink(), base);
        EXPECT_EQ(base->child_joint_names, std::vector<std::string>{"j1"});
        ASSERT_NE(model.getLink("l1"), nullptr);
        EXPECT_EQ(model.getLink("l1")->child_joint_names, std::vector<std::string>{"j2"});
        ASSERT_NE(model.getLink("l2"), nullptr);
        EXPECT_EQ(model.getLink("l2")->child_joint_names, std::vector<std::string>{"j3"});

        EXPECT_FLOAT_EQ(base->inertial.mass, 2.5f);
        EXPECT_FLOAT_EQ(base->inertial.origin.xyz.z, 0.05f);
        EXPECT_FLOAT_EQ(base->inertial.inertia[0][0], 0.1f);
        EXPECT_FLOAT_EQ(base->inertial.inertia[0][1], 0.02f);
        EXPECT_FLOAT_EQ(base->inertial.inertia[1][0], 0.02f);
        EXPECT_FLOAT_EQ(base->inertial.inertia[1][1], 0.2f);
        EXPECT_FLOAT_EQ(base->inertial.inertia[2][2], 0.3f);

        ASSERT_EQ(base->visuals.size(), 2u);
        const Visual &body = base->visuals[0];
        EXPECT_EQ(body.name, "body");
        EXPECT_FLOAT_EQ(body.origin.xyz.z, 0.1f);
        EXPECT_EQ(body.geometry.type, Geomtype::Box);
        ASSERT_EQ(body.geometry.params.size(), 3u);
        EXPECT_FLOAT_EQ(body.geometry.params[0], 1.0f);
        EXPECT_FLOAT_EQ(body.geometry.params[1], 2.0f);
        EXPECT_FLOAT_EQ(body.geometry.params[2], 3.0f);
        EXPECT_EQ(body.material.name, "steel");
        EXPECT_FLOAT_EQ(body.material.color.rgba.r, 0.5f);
        EXPECT_FLOAT_EQ(body.material.color.rgba.g, 0.25f);
        EXPECT_FLOAT_EQ(body.material.color.rgba.b, 0.75f);
        EXPECT_FLOAT_EQ(body.material.color.rgba.a, 1.0f);

        const Visual &logo = base->visuals[1];
        EXPECT_EQ(logo.name, "logo");
        EXPECT_EQ(logo.geometry.type, Geomtype::Mesh);
        EXPECT_EQ(logo.geometry.filename, "package://pkg/logo.stl");
        EXPECT_EQ(logo.geometry.scale, glm::vec3(2.0f));

        ASSERT_EQ(base->collisions.size(), 1u);
        EXPECT_EQ(base->collisions[0].name, "body_collision");
        EXPECT_EQ(base->collisions[0].geometry.type, Geomtype::Cylinder);
        ASSERT_EQ(base->collisions[0].geometry.params.size(), 2u);
        EXPECT_FLOAT_EQ(base->collisions[0].geometry.params[0], 0.5f);
        EXPECT_FLOAT_EQ(base->collisions[0].geometry.params[1], 1.2f);

        const Link *l1 = model.getLink("l1");
        ASSERT_NE(l1, nullptr);
        ASSERT_EQ(l1->visuals.size(), 1u);
        EXPECT_EQ(l1->visuals[0].geometry.type, Geomtype::Sphere);
        ASSERT_EQ(l1->visuals[0].geometry.params.size(), 1u);
        EXPECT_FLOAT_EQ(l1->visuals[0].geometry.params[0], 0.1f);

        const Joint *j1 = model.getJoint("j1");
        ASSERT_NE(j1, nullptr);
        EXPECT_EQ(j1->type, JointType::Revolute);
        EXPECT_EQ(j1->parent_link, "base");
        EXPECT_EQ(j1->child_link, "l1");
        EXPECT_EQ(j1->origin.xyz, glm::vec3(0.0f, 0.0f, 0.5f));
        EXPECT_EQ(j1->origin.rpy, glm::vec3(0.0f, 0.1f, 0.2f));
        EXPECT_EQ(j1->axis.xyz, glm::vec3(0.0f, 0.0f, 1.0f));
        EXPECT_FLOAT_EQ(j1->limit.lower, -1.5f);
        EXPECT_FLOAT_EQ(j1->limit.upper, 1.5f);
        EXPECT_FLOAT_EQ(j1->limit.effort, 10.0f);
        EXPECT_FLOAT_EQ(j1->limit.velocity, 2.0f);

        const Joint *j2 = model.getJoint("j2");
        ASSERT_NE(j2, nullptr);
        EXPECT_EQ(j2->type, JointType::Prismatic);
        EXPECT_FLOAT_EQ(j2->limit.upper, 0.4f);

        const Joint *j3 = model.getJoint("j3");
        ASSERT_NE(j3, nullptr);
        EXPECT_EQ(j3->type, JointType::Fixed);
        EXPECT_EQ(j3->origin.xyz, glm::vec3(0.0f, 0.0f, 0.3f));
    }

    TEST(RobotModel, AcceptsContinuousJointWithoutLimit)
    {
        RobotModel model;
        const std::string xml = withTwoLinks(
            R"(<joint name="j" type="continuous"><parent link="a"/><child link="b"/></joint>)");
        ASSERT_TRUE(parseXml(xml, model));
        ASSERT_NE(model.getJoint("j"), nullptr);
        EXPECT_EQ(model.getJoint("j")->type, JointType::Continuous);
    }

    TEST(RobotModel, UsesDefaultsForOptionalJointFields)
    {
        RobotModel model;
        const std::string xml = withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/><limit/></joint>)");
        ASSERT_TRUE(parseXml(xml, model));

        const Joint *j = model.getJoint("j");
        ASSERT_NE(j, nullptr);
        EXPECT_EQ(j->origin.xyz, glm::vec3(0.0f));
        EXPECT_EQ(j->origin.rpy, glm::vec3(0.0f));
        EXPECT_EQ(j->axis.xyz, glm::vec3(1.0f, 0.0f, 0.0f));
        EXPECT_FLOAT_EQ(j->limit.lower, 0.0f);
        EXPECT_FLOAT_EQ(j->limit.upper, 0.0f);
        EXPECT_FLOAT_EQ(j->limit.effort, 0.0f);
        EXPECT_FLOAT_EQ(j->limit.velocity, 0.0f);
    }

    TEST(RobotModel, UsesDefaultMeshScale)
    {
        RobotModel model;
        const std::string xml = withLinkBody(
            R"(<visual><geometry><mesh filename="a.stl"/></geometry></visual>)");
        ASSERT_TRUE(parseXml(xml, model));

        const Link *link = model.getLink("base");
        ASSERT_NE(link, nullptr);
        ASSERT_EQ(link->visuals.size(), 1u);
        EXPECT_EQ(link->visuals[0].geometry.scale, glm::vec3(1.0f));
    }

    TEST(RobotModel, RejectsLinkWithoutName)
    {
        expectParseFails(R"(<robot name="test"><link/></robot>)");
    }

    TEST(RobotModel, RejectsEmptyLinkName)
    {
        expectParseFails(R"(<robot name="test"><link name=""/></robot>)");
    }

    TEST(RobotModel, RejectsDuplicateLinkNames)
    {
        expectParseFails(R"(<robot name="test"><link name="a"/><link name="a"/></robot>)");
    }

    TEST(RobotModel, RejectsJointWithoutType)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j"><parent link="a"/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsInvalidJointType)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="hinge"><parent link="a"/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsJointWithoutParent)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsParentWithoutLinkAttribute)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsJointWithoutChild)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/></joint>)"));
    }

    TEST(RobotModel, RejectsRevoluteJointWithoutLimit)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsPrismaticJointWithoutLimit)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="prismatic"><parent link="a"/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsDuplicateJointNames)
    {
        expectParseFails(wrapRobot(
            R"(<link name="a"/><link name="b"/><link name="c"/>)"
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/></joint>)"
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="c"/></joint>)"));
    }

    TEST(RobotModel, RejectsUnknownParentLink)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="ghost"/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsUnknownChildLink)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="ghost"/></joint>)"));
    }

    TEST(RobotModel, RejectsJointWithSameParentAndChild)
    {
        expectParseFails(wrapRobot(
            R"(<link name="a"/><joint name="j" type="fixed"><parent link="a"/><child link="a"/></joint>)"));
    }

    TEST(RobotModel, RejectsLinkWithMultipleParents)
    {
        expectParseFails(wrapRobot(
            R"(<link name="a"/><link name="b"/><link name="c"/>)"
            R"(<joint name="j1" type="fixed"><parent link="a"/><child link="b"/></joint>)"
            R"(<joint name="j2" type="fixed"><parent link="c"/><child link="b"/></joint>)"));
    }

    TEST(RobotModel, RejectsMultipleRoots)
    {
        expectParseFails(wrapRobot(R"(<link name="a"/><link name="b"/>)"));
    }

    TEST(RobotModel, RejectsCyclicStructure)
    {
        expectParseFails(wrapRobot(
            R"(<link name="a"/><link name="b"/><link name="c"/>)"
            R"(<joint name="ab" type="fixed"><parent link="a"/><child link="b"/></joint>)"
            R"(<joint name="bc" type="fixed"><parent link="b"/><child link="c"/></joint>)"
            R"(<joint name="ca" type="fixed"><parent link="c"/><child link="a"/></joint>)"));
    }

    TEST(RobotModel, RejectsOriginWithTooFewNumbers)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/><origin xyz="1 2"/></joint>)"));
    }

    TEST(RobotModel, RejectsOriginWithTrailingJunk)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/><origin xyz="1 2 3 4"/></joint>)"));
    }

    TEST(RobotModel, RejectsNonNumericOrigin)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/><origin rpy="0 0 nope"/></joint>)"));
    }

    TEST(RobotModel, RejectsInvalidAxis)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/><axis xyz="0 0"/><limit/></joint>)"));
    }

    TEST(RobotModel, RejectsInvalidLimitValue)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/><limit lower="oops"/></joint>)"));
    }

    TEST(RobotModel, RejectsBoxWithNonPositiveSize)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><box size="1 2 0"/></geometry></visual>)"));
    }

    TEST(RobotModel, RejectsSphereWithoutRadius)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><sphere/></geometry></visual>)"));
    }

    TEST(RobotModel, RejectsCylinderWithoutLength)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><cylinder radius="1"/></geometry></visual>)"));
    }

    TEST(RobotModel, RejectsUnknownGeometryType)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><capsule radius="1"/></geometry></visual>)"));
    }

    TEST(RobotModel, RejectsMeshWithoutFilename)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><mesh/></geometry></visual>)"));
    }

    TEST(RobotModel, RejectsMeshWithInvalidScale)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><mesh filename="a.stl" scale="1 2"/></geometry></visual>)"));
    }

    TEST(RobotModel, RejectsVisualWithoutGeometry)
    {
        expectParseFails(withLinkBody(R"(<visual name="body"/>)"));
    }

    TEST(RobotModel, RejectsCollisionWithoutGeometry)
    {
        expectParseFails(withLinkBody(R"(<collision name="body"/>)"));
    }

    TEST(RobotModel, RejectsMaterialWithoutName)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><box size="1 1 1"/></geometry>)"
            R"(<material><color rgba="1 1 1 1"/></material></visual>)"));
    }

    TEST(RobotModel, RejectsColorWithWrongComponentCount)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="m"><color rgba="1 0 0"/></material></visual>)"));
    }

    TEST(RobotModel, RejectsColorComponentOutOfRange)
    {
        expectParseFails(withLinkBody(
            R"(<visual><geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="m"><color rgba="1.5 0 0 1"/></material></visual>)"));
    }

    TEST(RobotModel, RejectsInertialWithoutMass)
    {
        expectParseFails(withLinkBody(
            R"(<inertial><inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/></inertial>)"));
    }

    TEST(RobotModel, RejectsNegativeMass)
    {
        expectParseFails(withLinkBody(
            R"(<inertial><mass value="-1"/>)"
            R"(<inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/></inertial>)"));
    }

    TEST(RobotModel, RejectsNonNumericMass)
    {
        expectParseFails(withLinkBody(
            R"(<inertial><mass value="heavy"/>)"
            R"(<inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/></inertial>)"));
    }

    TEST(RobotModel, RejectsInertialWithoutInertia)
    {
        expectParseFails(withLinkBody(R"(<inertial><mass value="1"/></inertial>)"));
    }

    TEST(RobotModel, RejectsInertiaWithMissingComponent)
    {
        expectParseFails(withLinkBody(
            R"(<inertial><mass value="1"/>)"
            R"(<inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0"/></inertial>)"));
    }

    TEST(RobotModel, KeepsPreviousModelAfterFailedParse)
    {
        RobotModel model;
        ASSERT_TRUE(parseXml(R"(<robot name="first"><link name="base"/></robot>)", model));

        EXPECT_FALSE(parseXml(R"(<robot name="second"><link/></robot>)", model));

        EXPECT_EQ(model.getName(), "first");
        EXPECT_NE(model.getLink("base"), nullptr);
    }
}
