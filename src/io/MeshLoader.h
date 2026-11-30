#pragma once

#include "IoTypes.h"

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

namespace urdf_renderer::io
{
    // 负责 STL/OBJ/DAE 网格文件的读取与归一化：三角化、补法线/UV、展开节点变换，
    // 并按解析后的绝对路径缓存 CPU 数据，同一文件只解码一次。
    // 坐标约定沿用文件本身（URDF 模型通常已是 Z-up、米），不做按格式猜测的轴/单位转换。
    class MeshLoader
    {
    public:
        // 命中缓存直接返回；失败时不写缓存。返回共享所有权，缓存清空后数据仍可安全使用。
        IoResult<std::shared_ptr<const MeshData>> load(const std::filesystem::path &resolvedPath);

        // 只查缓存，不触发加载；未命中返回 nullptr。
        std::shared_ptr<const MeshData> find(const std::filesystem::path &resolvedPath) const;

        void clear();

    private:
        std::unordered_map<std::string, std::shared_ptr<const MeshData>> cache_;
    };
}
