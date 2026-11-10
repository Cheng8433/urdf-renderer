#pragma once

#include "tinyxml2.h"
#include <glm/glm.hpp>

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace urdf_renderer::core
{
    using namespace tinyxml2;

    enum class JointType
    {
        Revolute,
        Continuous,
        Prismatic,
        Fixed,
        Floating,
        Planar
    };
    enum class Geomtype
    {
        Box,
        Sphere,
        Cylinder,
        Mesh
    };

    struct Color
    {
       glm::vec4 rgba{0.20f,0.40f, 0.90f, 1.0f};  //默认蓝色
    };

    struct Origin
    {
        glm::vec3 xyz{0.0f}; // 位置
        glm::vec3 rpy{0.0f}; // 欧拉角（roll, pitch, yaw�???
    };

    struct Axis
    {
        glm::vec3 xyz{1.0f, 0.0f, 0.0f};
    };

    struct JointLimits
    {
        float lower = 0.0f;
        float upper = 0.0f;
        float effort = 0.0f;
        float velocity = 0.0f;
    };

    struct Geometry
    {
        Geomtype type{};
        std::vector<float> params;
        std::string filename;
        glm::vec3 scale{1.0f};
    };

    struct Inertial
    {
        Origin origin;
        float mass = 0.0f;
        glm::mat3 inertia{1.0f}; // 或存 6 个独立分�???
    };

    struct Material
    {
        std::string name;
        Color color;
    };

    struct Visual
    {
        std::string name;
        Origin origin;
        Geometry geometry;
        Material material;
    };

    struct Collision
    {
        std::string name;
        Origin origin;
        Geometry geometry;
    };

    struct Link
    {
        std::string name;
        Origin origin;
        Inertial inertial;
        std::vector<Visual> visuals;
        std::vector<Collision> collisions;
        std::vector<std::string> child_joint_names;
    };

    struct Joint
    {
        std::string name;
        JointType type;
        std::string parent_link;
        std::string child_link;
        Origin origin;
        Axis axis;
        JointLimits limit;
    };

    class RobotModel
    {
    public:
        bool initByURDF(const std::filesystem::path &path);

        const std::string &getName() const;
        const Link *getRootLink() const;
        const Link *getLink(const std::string &name) const;
        const Joint *getJoint(const std::string &name) const;

    private:
        std::optional<Link> parseLink(const XMLElement& link);
        std::optional<Joint> parseJoint(const XMLElement& joint);
        std::optional<Origin> parseOrigin(const XMLElement& origin);
        std::optional<Inertial> parseInertial(const XMLElement& inertial);
        std::optional<Geometry> parseGeometry(const XMLElement& geometry);
        std::optional<Visual> parseVisual(const XMLElement& visual);
        std::optional<Collision> parseCollision(const XMLElement& collision);
        std::optional<Axis> parseAxis(const XMLElement& axis);
        std::optional<JointLimits> parseJointLimit(const XMLElement& jointLimits);
        std::optional<Material> parseMaterial(const XMLElement& material);
        std::optional<Color> parseColor(const XMLElement& color);

        std::string name_;
        std::map<std::string, Link> links_;
        std::map<std::string, Joint> joints_;
        std::string root_link_name_;
    };
}
