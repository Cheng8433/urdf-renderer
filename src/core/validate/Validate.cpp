#include "validate/Validate.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace urdf_renderer::core
{
    namespace
    {
        std::size_t countErrors(const std::vector<Diagnostic> &diagnostics)
        {
            std::size_t count = 0;
            for (const Diagnostic &diagnostic : diagnostics)
            {
                if (diagnostic.severity == Severity::Error)
                    ++count;
            }
            return count;
        }
    }

    bool validate(const RobotModel &robot, std::vector<Diagnostic> &diagnostics)
    {
        const std::size_t errors_before = countErrors(diagnostics);

        if (robot.links.empty())
        {
            addError(diagnostics, "URDF1001", "robot", 0, "没有找到任何 <link>");
            return false;
        }

        std::map<std::string, std::string> parent_of;
        for (const auto &[joint_name, joint] : robot.joints)
        {
            const std::string path = "robot/joint[@name=" + joint_name + "]";

            const bool parent_exists = robot.links.contains(joint.parent_link);
            const bool child_exists = robot.links.contains(joint.child_link);

            if (!parent_exists)
                addError(diagnostics, "URDF1002", path, 0, "parent link '" + joint.parent_link + "' 不存在");
            if (!child_exists)
                addError(diagnostics, "URDF1003", path, 0, "child link '" + joint.child_link + "' 不存在");
            if (joint.parent_link == joint.child_link)
                addError(diagnostics, "URDF1004", path, 0, "parent 与 child 不能是同一个 link");

            if (child_exists)
            {
                [[maybe_unused]] auto [it, first_parent] = parent_of.emplace(joint.child_link, joint.parent_link);
                if (!first_parent)
                    addError(diagnostics, "URDF1005", path, 0, "link '" + joint.child_link + "' 有多个父 joint");
            }

            if (joint.mimic && !robot.joints.contains(joint.mimic->joint))
                addWarning(diagnostics, "URDF1006", path, 0, "mimic 目标 '" + joint.mimic->joint + "' 不存在");
        }

        std::set<std::string> child_links;
        for (const auto &[joint_name, joint] : robot.joints)
            child_links.insert(joint.child_link);

        std::vector<std::string> roots;
        for (const auto &[link_name, link] : robot.links)
        {
            if (!child_links.contains(link_name))
                roots.push_back(link_name);
        }

        if (roots.size() != 1)
        {
            addError(diagnostics, "URDF1007", "robot", 0, "需要恰好一个根 link，实际找到 " + std::to_string(roots.size()) + " 个");
        }
        else
        {
            std::set<std::string> visited;
            std::vector<std::string> stack{roots.front()};
            bool cyclic = false;

            while (!stack.empty())
            {
                std::string current = std::move(stack.back());
                stack.pop_back();

                if (!visited.insert(current).second)
                {
                    addError(diagnostics, "URDF1008", "robot/link[@name=" + current + "]", 0, "link 被重复访问，结构存在环");
                    cyclic = true;
                    break;
                }

                for (const std::string &joint_name : robot.getChildJointNames(current))
                {
                    const auto it = robot.joints.find(joint_name);
                    if (it == robot.joints.end())
                        continue;

                    const std::string &child = it->second.child_link;
                    if (robot.links.contains(child))
                        stack.push_back(child);
                }
            }

            if (!cyclic && visited.size() != robot.links.size())
                addError(diagnostics, "URDF1009", "robot", 0, "从根 link 出发无法访问全部 link（存在环或断连）");
        }

        return countErrors(diagnostics) == errors_before;
    }
}
