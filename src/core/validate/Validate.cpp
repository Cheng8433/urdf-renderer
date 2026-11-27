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

        // 沿 mimic 链向上走，遇到重复节点即说明存在环（包括回到起点）。
        bool mimicChainHasCycle(const RobotModel &robot, const std::string &joint_name)
        {
            std::set<std::string> visited;
            std::string current = joint_name;

            while (true)
            {
                if (!visited.insert(current).second)
                    return true;

                const auto it = robot.joints.find(current);
                if (it == robot.joints.end() || !it->second.mimic)
                    return false;

                current = it->second.mimic->joint;
            }
        }
    }

    int SourceLines::linkLine(const std::string &name) const
    {
        const auto it = links.find(name);
        return it == links.end() ? 0 : it->second;
    }

    int SourceLines::jointLine(const std::string &name) const
    {
        const auto it = joints.find(name);
        return it == joints.end() ? 0 : it->second;
    }

    bool validate(RobotModel &robot, const SourceLines &lines, std::vector<Diagnostic> &diagnostics)
    {
        const std::size_t errors_before = countErrors(diagnostics);

        if (robot.links.empty())
        {
            addError(diagnostics, "URDF1001", "robot", lines.robot, "没有找到任何 <link>");
            return false;
        }

        std::map<std::string, std::string> parent_of;
        for (const auto &[joint_name, joint] : robot.joints)
        {
            const std::string path = "robot/joint[@name=" + joint_name + "]";
            const int line = lines.jointLine(joint_name);

            const bool parent_exists = robot.links.contains(joint.parent_link);
            const bool child_exists = robot.links.contains(joint.child_link);

            if (!parent_exists)
                addError(diagnostics, "URDF1002", path, line, "parent link '" + joint.parent_link + "' 不存在");
            if (!child_exists)
                addError(diagnostics, "URDF1003", path, line, "child link '" + joint.child_link + "' 不存在");
            if (joint.parent_link == joint.child_link)
                addError(diagnostics, "URDF1004", path, line, "parent 与 child 不能是同一个 link");

            if (child_exists)
            {
                [[maybe_unused]] auto [it, first_parent] = parent_of.emplace(joint.child_link, joint.parent_link);
                if (!first_parent)
                    addError(diagnostics, "URDF1005", path, line, "link '" + joint.child_link + "' 有多个父 joint");
            }
        }

        // mimic 允许目标后置定义，所以等所有 joint 建好后再统一检查；
        // 无效联动直接断开（降级为普通关节），避免后续 FK 走入环或悬空引用。
        for (auto &[joint_name, joint] : robot.joints)
        {
            if (!joint.mimic)
                continue;

            const std::string path = "robot/joint[@name=" + joint_name + "]";
            const int line = lines.jointLine(joint_name);
            if (joint.mimic->joint == joint_name)
            {
                addWarning(diagnostics, "URDF1006", path, line, "mimic 目标指向自身，已断开联动");
                joint.mimic.reset();
            }
            else if (!robot.joints.contains(joint.mimic->joint))
            {
                addWarning(diagnostics, "URDF1006", path, line,
                           "mimic 目标 '" + joint.mimic->joint + "' 不存在，已断开联动");
                joint.mimic.reset();
            }
            else if (mimicChainHasCycle(robot, joint_name))
            {
                addWarning(diagnostics, "URDF1010", path, line, "mimic 链存在环，已断开联动");
                joint.mimic.reset();
            }
        }

        const std::vector<std::string> roots = robot.findRootLinks();
        if (roots.size() != 1)
        {
            addError(diagnostics, "URDF1007", "robot", lines.robot,
                     "需要恰好一个根 link，实际找到 " + std::to_string(roots.size()) + " 个");
        }
        else
        {
            robot.root_link = roots.front();

            std::set<std::string> visited;
            std::vector<std::string> stack{roots.front()};
            bool cyclic = false;

            while (!stack.empty())
            {
                std::string current = std::move(stack.back());
                stack.pop_back();

                if (!visited.insert(current).second)
                {
                    addError(diagnostics, "URDF1008", "robot/link[@name=" + current + "]", lines.linkLine(current),
                             "link 被重复访问，结构存在环");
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
                addError(diagnostics, "URDF1009", "robot", lines.robot, "从根 link 出发无法访问全部 link（存在环或断连）");
        }

        return countErrors(diagnostics) == errors_before;
    }
}
