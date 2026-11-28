#include "diagnostic/Diagnostic.h"
#include "model/RobotModel.h"
#include "parser/UrdfParser.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <variant>
#include <vector>

namespace urdf_renderer::core
{
    namespace
    {
        ParseResult parseXml(const std::string &xml)
        {
            return UrdfParser{}.parseString(xml);
        }

        bool hasDiagnostic(const ParseResult &result, const std::string &code)
        {
            return std::any_of(result.diagnostics.begin(), result.diagnostics.end(),
                               [&code](const Diagnostic &diagnostic) { return diagnostic.code == code; });
        }

        const Diagnostic *findDiagnostic(const ParseResult &result, const std::string &code)
        {
            for (const Diagnostic &diagnostic : result.diagnostics)
            {
                if (diagnostic.code == code)
                    return &diagnostic;
            }
            return nullptr;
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
            const ParseResult result = parseXml(xml);
            EXPECT_FALSE(result.ok());
            EXPECT_FALSE(result.robot.has_value());
        }
    }

    TEST(RobotModel, ParsesMinimalRobot)
    {
        const ParseResult result = parseXml(R"(<robot name="minimal"><link name="base"/></robot>)");
        ASSERT_TRUE(result.ok());
        ASSERT_TRUE(result.robot.has_value());

        const RobotModel &model = *result.robot;
        EXPECT_EQ(model.getName(), "minimal");
        ASSERT_NE(model.getRootLink(), nullptr);
        EXPECT_EQ(model.getRootLink()->name, "base");
        EXPECT_EQ(model.getLink("base"), model.getRootLink());
        EXPECT_EQ(model.getLink("missing"), nullptr);
        EXPECT_EQ(model.getJoint("missing"), nullptr);
    }

    TEST(RobotModel, RejectsMissingFile)
    {
        UrdfParser parser;
        const auto path = std::filesystem::path(::testing::TempDir()) / "urdf_renderer_no_such_file.urdf";
        const ParseResult result = parser.parseFile(path);
        EXPECT_FALSE(result.ok());
        EXPECT_TRUE(hasDiagnostic(result, "URDF0001"));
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
        const ParseResult result = parseXml(R"(<robot name="test"/>)");
        EXPECT_FALSE(result.ok());

        const Diagnostic *diagnostic = findDiagnostic(result, "URDF1001");
        ASSERT_NE(diagnostic, nullptr);
        EXPECT_EQ(diagnostic->line, 1);
    }

    TEST(RobotModel, ReportsLineNumbersForModelLevelErrors)
    {
        // 行号来自解析期侧表：joint 位于第 4 行，robot 位于第 1 行。
        const std::string xml =
            "<robot name=\"test\">\n"
            "  <link name=\"a\"/>\n"
            "  <link name=\"b\"/>\n"
            "  <joint name=\"j\" type=\"fixed\">\n"
            "    <parent link=\"ghost\"/>\n"
            "    <child link=\"b\"/>\n"
            "  </joint>\n"
            "</robot>";

        const ParseResult result = parseXml(xml);
        EXPECT_FALSE(result.ok());

        const Diagnostic *parent = findDiagnostic(result, "URDF1002");
        ASSERT_NE(parent, nullptr);
        EXPECT_EQ(parent->line, 4);

        const Diagnostic *connectivity = findDiagnostic(result, "URDF1009");
        ASSERT_NE(connectivity, nullptr);
        EXPECT_EQ(connectivity->line, 1);
    }

    TEST(RobotModel, AcceptsRobotWithoutName)
    {
        const ParseResult result = parseXml(R"(<robot><link name="base"/></robot>)");
        ASSERT_TRUE(result.ok());
        EXPECT_TRUE(result.robot->getName().empty());
        EXPECT_TRUE(hasDiagnostic(result, "URDF0004"));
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

        const ParseResult result = parseXml(xml);
        ASSERT_TRUE(result.ok());
        const RobotModel &model = *result.robot;
        EXPECT_EQ(model.getName(), "arm");

        const Link *base = model.getLink("base");
        ASSERT_NE(base, nullptr);
        EXPECT_EQ(model.getRootLink(), base);
        EXPECT_EQ(model.getChildJointNames("base"), std::vector<std::string>{"j1"});
        EXPECT_EQ(model.getChildJointNames("l1"), std::vector<std::string>{"j2"});
        EXPECT_EQ(model.getChildJointNames("l2"), std::vector<std::string>{"j3"});

        ASSERT_TRUE(base->inertial.has_value());
        const Inertial &inertial = *base->inertial;
        EXPECT_DOUBLE_EQ(inertial.mass, 2.5);
        EXPECT_DOUBLE_EQ(inertial.origin.xyz.z, 0.05);
        EXPECT_DOUBLE_EQ(inertial.inertia[0][0], 0.1);
        EXPECT_DOUBLE_EQ(inertial.inertia[0][1], 0.02);
        EXPECT_DOUBLE_EQ(inertial.inertia[1][0], 0.02);
        EXPECT_DOUBLE_EQ(inertial.inertia[1][1], 0.2);
        EXPECT_DOUBLE_EQ(inertial.inertia[2][2], 0.3);

        ASSERT_EQ(base->visuals.size(), 2u);
        const Visual &body = base->visuals[0];
        EXPECT_EQ(body.name, "body");
        EXPECT_DOUBLE_EQ(body.origin.xyz.z, 0.1);

        ASSERT_TRUE(std::holds_alternative<BoxGeometry>(body.geometry.shape));
        const BoxGeometry &box = std::get<BoxGeometry>(body.geometry.shape);
        EXPECT_EQ(box.size, glm::dvec3(1.0, 2.0, 3.0));
        EXPECT_EQ(getGeometryType(body.geometry), Geomtype::Box);

        EXPECT_EQ(body.material.name, "steel");
        EXPECT_DOUBLE_EQ(body.material.color.rgba.r, 0.5);
        EXPECT_DOUBLE_EQ(body.material.color.rgba.g, 0.25);
        EXPECT_DOUBLE_EQ(body.material.color.rgba.b, 0.75);
        EXPECT_DOUBLE_EQ(body.material.color.rgba.a, 1.0);

        const Visual &logo = base->visuals[1];
        EXPECT_EQ(logo.name, "logo");
        ASSERT_TRUE(std::holds_alternative<MeshGeometry>(logo.geometry.shape));
        const MeshGeometry &mesh = std::get<MeshGeometry>(logo.geometry.shape);
        EXPECT_EQ(mesh.filename, "package://pkg/logo.stl");
        EXPECT_EQ(mesh.scale, glm::dvec3(2.0));
        EXPECT_EQ(getGeometryType(logo.geometry), Geomtype::Mesh);

        ASSERT_EQ(base->collisions.size(), 1u);
        EXPECT_EQ(base->collisions[0].name, "body_collision");
        ASSERT_TRUE(std::holds_alternative<CylinderGeometry>(base->collisions[0].geometry.shape));
        const CylinderGeometry &cylinder = std::get<CylinderGeometry>(base->collisions[0].geometry.shape);
        EXPECT_DOUBLE_EQ(cylinder.radius, 0.5);
        EXPECT_DOUBLE_EQ(cylinder.length, 1.2);

        const Link *l1 = model.getLink("l1");
        ASSERT_NE(l1, nullptr);
        ASSERT_EQ(l1->visuals.size(), 1u);
        ASSERT_TRUE(std::holds_alternative<SphereGeometry>(l1->visuals[0].geometry.shape));
        const SphereGeometry &sphere = std::get<SphereGeometry>(l1->visuals[0].geometry.shape);
        EXPECT_DOUBLE_EQ(sphere.radius, 0.1);

        const Joint *j1 = model.getJoint("j1");
        ASSERT_NE(j1, nullptr);
        EXPECT_EQ(j1->type, JointType::Revolute);
        EXPECT_EQ(j1->parent_link, "base");
        EXPECT_EQ(j1->child_link, "l1");
        EXPECT_EQ(j1->origin.xyz, glm::dvec3(0.0, 0.0, 0.5));
        EXPECT_EQ(j1->origin.rpy, glm::dvec3(0.0, 0.1, 0.2));
        EXPECT_EQ(j1->axis.xyz, glm::dvec3(0.0, 0.0, 1.0));
        ASSERT_TRUE(j1->limit.has_value());
        EXPECT_DOUBLE_EQ(j1->limit->lower, -1.5);
        EXPECT_DOUBLE_EQ(j1->limit->upper, 1.5);
        EXPECT_DOUBLE_EQ(j1->limit->effort, 10.0);
        EXPECT_DOUBLE_EQ(j1->limit->velocity, 2.0);

        const Joint *j2 = model.getJoint("j2");
        ASSERT_NE(j2, nullptr);
        EXPECT_EQ(j2->type, JointType::Prismatic);
        ASSERT_TRUE(j2->limit.has_value());
        EXPECT_DOUBLE_EQ(j2->limit->upper, 0.4);

        const Joint *j3 = model.getJoint("j3");
        ASSERT_NE(j3, nullptr);
        EXPECT_EQ(j3->type, JointType::Fixed);
        EXPECT_EQ(j3->origin.xyz, glm::dvec3(0.0, 0.0, 0.3));
    }

    TEST(RobotModel, AcceptsContinuousJointWithoutLimit)
    {
        const ParseResult result = parseXml(withTwoLinks(
            R"(<joint name="j" type="continuous"><parent link="a"/><child link="b"/></joint>)"));
        ASSERT_TRUE(result.ok());

        const Joint *j = result.robot->getJoint("j");
        ASSERT_NE(j, nullptr);
        EXPECT_EQ(j->type, JointType::Continuous);
        EXPECT_FALSE(j->limit.has_value());
    }

    TEST(RobotModel, UsesDefaultsForOptionalJointFields)
    {
        const ParseResult result = parseXml(withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/><limit/></joint>)"));
        ASSERT_TRUE(result.ok());

        const Joint *j = result.robot->getJoint("j");
        ASSERT_NE(j, nullptr);
        EXPECT_EQ(j->origin.xyz, glm::dvec3(0.0));
        EXPECT_EQ(j->origin.rpy, glm::dvec3(0.0));
        EXPECT_EQ(j->axis.xyz, glm::dvec3(1.0, 0.0, 0.0));
        ASSERT_TRUE(j->limit.has_value());
        EXPECT_DOUBLE_EQ(j->limit->lower, 0.0);
        EXPECT_DOUBLE_EQ(j->limit->upper, 0.0);
        EXPECT_DOUBLE_EQ(j->limit->effort, 0.0);
        EXPECT_DOUBLE_EQ(j->limit->velocity, 0.0);
    }

    TEST(RobotModel, UsesDefaultMeshScale)
    {
        const ParseResult result = parseXml(withLinkBody(
            R"(<visual><geometry><mesh filename="a.stl"/></geometry></visual>)"));
        ASSERT_TRUE(result.ok());

        const Link *link = result.robot->getLink("base");
        ASSERT_NE(link, nullptr);
        ASSERT_EQ(link->visuals.size(), 1u);
        ASSERT_TRUE(std::holds_alternative<MeshGeometry>(link->visuals[0].geometry.shape));
        EXPECT_EQ(std::get<MeshGeometry>(link->visuals[0].geometry.shape).scale, glm::dvec3(1.0));
    }

    TEST(RobotModel, ParsesMimicJoint)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<link name="a"/><link name="b"/>)"
            R"(<joint name="j" type="prismatic">)"
            R"(<parent link="a"/><child link="b"/><limit/>)"
            R"(<mimic joint="master" multiplier="-2" offset="0.5"/></joint>)"));
        ASSERT_TRUE(result.ok());

        const Joint *j = result.robot->getJoint("j");
        ASSERT_NE(j, nullptr);
        // 目标关节不存在：validate 告警并断开联动
        EXPECT_FALSE(j->mimic.has_value());
        EXPECT_TRUE(hasDiagnostic(result, "URDF1006"));
    }

    TEST(RobotModel, ParsesMimicJointAttributes)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<link name="a"/><link name="b"/><link name="c"/>)"
            R"(<joint name="master" type="prismatic">)"
            R"(<parent link="b"/><child link="c"/><limit/></joint>)"
            R"(<joint name="j" type="prismatic">)"
            R"(<parent link="a"/><child link="b"/><limit/>)"
            R"(<mimic joint="master" multiplier="-2" offset="0.5"/></joint>)"));
        ASSERT_TRUE(result.ok());

        const Joint *j = result.robot->getJoint("j");
        ASSERT_NE(j, nullptr);
        ASSERT_TRUE(j->mimic.has_value());
        EXPECT_EQ(j->mimic->joint, "master");
        EXPECT_DOUBLE_EQ(j->mimic->multiplier, -2.0);
        EXPECT_DOUBLE_EQ(j->mimic->offset, 0.5);
    }

    TEST(RobotModel, DropsMimicCycle)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<link name="a"/><link name="b"/><link name="c"/>)"
            R"(<joint name="j1" type="fixed"><parent link="a"/><child link="b"/><mimic joint="j2"/></joint>)"
            R"(<joint name="j2" type="fixed"><parent link="b"/><child link="c"/><mimic joint="j1"/></joint>)"));
        ASSERT_TRUE(result.ok());
        EXPECT_TRUE(hasDiagnostic(result, "URDF1010"));

        const Joint *j1 = result.robot->getJoint("j1");
        const Joint *j2 = result.robot->getJoint("j2");
        ASSERT_NE(j1, nullptr);
        ASSERT_NE(j2, nullptr);
        EXPECT_TRUE(!j1->mimic.has_value() || !j2->mimic.has_value());
    }

    TEST(RobotModel, ResolvesRobotLevelMaterialReference)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<material name="blue"><color rgba="0.1 0.2 0.3 1"/></material>)"
            R"(<link name="base"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="blue"/></visual></link>)"));
        ASSERT_TRUE(result.ok());

        ASSERT_NE(result.robot->getMaterial("blue"), nullptr);
        EXPECT_DOUBLE_EQ(result.robot->getMaterial("blue")->color.rgba.b, 0.3);

        const Link *base = result.robot->getLink("base");
        ASSERT_NE(base, nullptr);
        ASSERT_EQ(base->visuals.size(), 1u);
        EXPECT_EQ(base->visuals[0].material.name, "blue");
        EXPECT_DOUBLE_EQ(base->visuals[0].material.color.rgba.r, 0.1);
        EXPECT_DOUBLE_EQ(base->visuals[0].material.color.rgba.g, 0.2);
        EXPECT_DOUBLE_EQ(base->visuals[0].material.color.rgba.b, 0.3);
    }

    TEST(RobotModel, RegistersInlineMaterialForLaterLinks)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<link name="a"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="white"><color rgba="1 1 1 1"/></material>)"
            R"(</visual></link>)"
            R"(<link name="b"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="white"/></visual></link>)"
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/></joint>)"));
        ASSERT_TRUE(result.ok());
        EXPECT_FALSE(hasDiagnostic(result, "URDF1902"));

        ASSERT_NE(result.robot->getMaterial("white"), nullptr);
        EXPECT_DOUBLE_EQ(result.robot->getMaterial("white")->color.rgba.r, 1.0);

        const Link *b = result.robot->getLink("b");
        ASSERT_NE(b, nullptr);
        ASSERT_EQ(b->visuals.size(), 1u);
        EXPECT_EQ(b->visuals[0].material.name, "white");
        EXPECT_DOUBLE_EQ(b->visuals[0].material.color.rgba.g, 1.0);
    }

    TEST(RobotModel, InlineMaterialReusesExistingGlobalDefinition)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<material name="white"><color rgba="0.5 0.5 0.5 1"/></material>)"
            R"(<link name="a"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="white"><color rgba="1 1 1 1"/></material>)"
            R"(</visual></link>)"));
        ASSERT_TRUE(result.ok());

        // 先定义者生效：内联颜色不覆盖 robot 级定义。
        ASSERT_NE(result.robot->getMaterial("white"), nullptr);
        EXPECT_DOUBLE_EQ(result.robot->getMaterial("white")->color.rgba.r, 0.5);

        const Link *a = result.robot->getLink("a");
        ASSERT_NE(a, nullptr);
        ASSERT_EQ(a->visuals.size(), 1u);
        EXPECT_DOUBLE_EQ(a->visuals[0].material.color.rgba.r, 0.5);
    }

    TEST(RobotModel, ParsesRobotLevelMaterialTexture)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<material name="painted"><texture filename="textures/paint.png"/></material>)"
            R"(<link name="base"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="painted"/></visual></link>)"));
        ASSERT_TRUE(result.ok());

        const Material *painted = result.robot->getMaterial("painted");
        ASSERT_NE(painted, nullptr);
        ASSERT_TRUE(painted->texture.has_value());
        EXPECT_EQ(painted->texture->fileName, "textures/paint.png");
        EXPECT_EQ(painted->texture->path.filename().string(), "paint.png");
        EXPECT_EQ(painted->texture->path.parent_path().filename().string(), "textures");

        const Link *base = result.robot->getLink("base");
        ASSERT_NE(base, nullptr);
        ASSERT_EQ(base->visuals.size(), 1u);
        ASSERT_TRUE(base->visuals[0].material.texture.has_value());
        EXPECT_EQ(base->visuals[0].material.texture->fileName, "textures/paint.png");
    }

    TEST(RobotModel, RegistersInlineTextureForLaterLinks)
    {
        const ParseResult result = parseXml(wrapRobot(
            R"(<link name="a"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="painted"><texture filename="skin.png"/></material>)"
            R"(</visual></link>)"
            R"(<link name="b"><visual>)"
            R"(<geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="painted"/></visual></link>)"
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/></joint>)"));
        ASSERT_TRUE(result.ok());
        EXPECT_FALSE(hasDiagnostic(result, "URDF1902"));

        const Material *painted = result.robot->getMaterial("painted");
        ASSERT_NE(painted, nullptr);
        ASSERT_TRUE(painted->texture.has_value());
        EXPECT_EQ(painted->texture->fileName, "skin.png");

        const Link *b = result.robot->getLink("b");
        ASSERT_NE(b, nullptr);
        ASSERT_EQ(b->visuals.size(), 1u);
        ASSERT_TRUE(b->visuals[0].material.texture.has_value());
        EXPECT_EQ(b->visuals[0].material.texture->fileName, "skin.png");
    }

    TEST(RobotModel, RejectsTextureWithoutFilename)
    {
        const ParseResult result = parseXml(withLinkBody(
            R"(<visual><geometry><box size="1 1 1"/></geometry>)"
            R"(<material name="m"><texture/></material></visual>)"));
        EXPECT_FALSE(result.ok());
        EXPECT_FALSE(result.robot.has_value());
        EXPECT_TRUE(hasDiagnostic(result, "URDF1603"));
    }

    TEST(RobotModel, DowngradesFloatingJointToFixed)
    {
        const ParseResult result = parseXml(withTwoLinks(
            R"(<joint name="j" type="floating"><parent link="a"/><child link="b"/></joint>)"));
        ASSERT_TRUE(result.ok());

        const Joint *j = result.robot->getJoint("j");
        ASSERT_NE(j, nullptr);
        EXPECT_EQ(j->type, JointType::Fixed);
        EXPECT_TRUE(hasDiagnostic(result, "URDF2304"));
    }

    TEST(RobotModel, NormalizesAxisAndFallsBackOnZeroVector)
    {
        const ParseResult result = parseXml(withTwoLinks(
            R"(<joint name="scaled" type="continuous"><parent link="a"/><child link="b"/>)"
            R"(<axis xyz="0 0 2"/></joint>)"));

        const Joint *scaled = result.robot ? result.robot->getJoint("scaled") : nullptr;
        ASSERT_NE(scaled, nullptr);
        EXPECT_EQ(scaled->axis.xyz, glm::dvec3(0.0, 0.0, 1.0));

        const ParseResult zero_result = parseXml(withTwoLinks(
            R"(<joint name="zero" type="continuous"><parent link="a"/><child link="b"/>)"
            R"(<axis xyz="0 0 0"/></joint>)"));
        ASSERT_TRUE(zero_result.ok());
        const Joint *zero = zero_result.robot->getJoint("zero");
        ASSERT_NE(zero, nullptr);
        EXPECT_EQ(zero->axis.xyz, glm::dvec3(1.0, 0.0, 0.0));
        EXPECT_TRUE(hasDiagnostic(zero_result, "URDF1202"));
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

    TEST(RobotModel, RejectsNonFiniteOrigin)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/><origin xyz="nan 0 0"/></joint>)"));
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="fixed"><parent link="a"/><child link="b"/><origin rpy="0 inf 0"/></joint>)"));
    }

    TEST(RobotModel, RejectsNonFiniteAxis)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="continuous"><parent link="a"/><child link="b"/><axis xyz="nan 0 0"/></joint>)"));
    }

    TEST(RobotModel, RejectsNonFiniteLimit)
    {
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/><limit lower="nan"/></joint>)"));
        expectParseFails(withTwoLinks(
            R"(<joint name="j" type="revolute"><parent link="a"/><child link="b"/><limit velocity="inf"/></joint>)"));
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

    TEST(RobotModel, FailedParseReturnsNoModel)
    {
        const ParseResult result = parseXml(R"(<robot name="test"><link/></robot>)");
        EXPECT_FALSE(result.ok());
        EXPECT_FALSE(result.robot.has_value());
        EXPECT_FALSE(result.diagnostics.empty());
    }
}
