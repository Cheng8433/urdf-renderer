#pragma once

#include <glm/glm.hpp>

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include <numbers>

namespace urdf_renderer::core
{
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
        glm::dvec4 rgba{0.20, 0.40, 0.90, 1.0};
    };

    struct Texture
    {
        std::string fileName;
        std::filesystem::path path;
    };
    struct Origin
    {
        glm::dvec3 xyz{0.0};
        glm::dvec3 rpy{0.0};
    };

    struct Axis
    {
        glm::dvec3 xyz{1.0, 0.0, 0.0};
    };

    struct JointLimits
    {
        double lower = 0.0;
        double upper = 0.0;
        double effort = 0.0;
        double velocity = 0.0;
    };

    struct BoxGeometry
    {
        glm::dvec3 size{1.0};
    };

    struct SphereGeometry
    {
        double radius = 1.0;
    };

    struct CylinderGeometry
    {
        double radius = 1.0;
        double length = 1.0;
    };

    struct MeshGeometry
    {
        std::string filename;
        std::filesystem::path resolved;
        glm::dvec3 scale{1.0};
    };

    struct Geometry
    {
        std::variant<BoxGeometry, SphereGeometry, CylinderGeometry, MeshGeometry> shape{BoxGeometry{}};
    };

    Geomtype getGeometryType(const Geometry &geometry);

    struct Inertial
    {
        Origin origin;
        double mass = 0.0;
        glm::dmat3 inertia{1.0};
    };

    struct Material
    {
        std::string name;
        Color color;
        std::optional<Texture> texture;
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

    struct Mimic
    {
        std::string joint;
        double multiplier = 1.0;
        double offset = 0.0;
    };

    struct Link
    {
        std::string name;
        std::optional<Inertial> inertial;
        std::vector<Visual> visuals;
        std::vector<Collision> collisions;
    };

    struct Joint
    {
        std::string name;
        JointType type{JointType::Fixed};
        std::string parent_link;
        std::string child_link;
        Origin origin;
        Axis axis;
        std::optional<JointLimits> limit;
        std::optional<Mimic> mimic;
    };

    struct JointRange
    {
        double lower;
        double upper;
    };
    inline std::optional<JointRange> jointRange(const Joint &joint)
    {
        switch (joint.type)
        {
        case JointType::Revolute:
        case JointType::Prismatic:
            return JointRange{joint.limit->lower, joint.limit->upper}; // 解析器保证存在（URDF2309）
        case JointType::Continuous:
            return JointRange{-std::numbers::pi, std::numbers::pi}; // 无 limit，约定一圏
        default:
            return std::nullopt; // fixed/floating/planar 不给滑块
        }
    }
    struct RobotModel
    {
        std::string name;
        std::map<std::string, Link> links;
        std::map<std::string, Joint> joints;
        std::map<std::string, Material> materials;
        std::map<std::string, std::vector<std::string>> child_joint_names;
        std::string root_link;

        // 访问器约定（与 std::map::find 一致）：
        // - 查找已有对象用 const T*，返回 nullptr 表示不存在，不拷贝对象；
        const std::string &getName() const;
        const Link *getRootLink() const;
        const Link *getLink(const std::string &name) const;
        const Joint *getJoint(const std::string &name) const;
        const Material *getMaterial(const std::string &name) const;
        const std::vector<std::string> &getChildJointNames(const std::string &link_name) const;
        // 解析器与 validate 共用这一实现，避免两处各算一遍。
        std::vector<std::string> findRootLinks() const;
    };
}
