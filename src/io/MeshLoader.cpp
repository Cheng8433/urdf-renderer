#include "MeshLoader.h"

namespace urdf_renderer::io
{
    namespace
    {
        std::string cacheKey(const std::filesystem::path &resolvedPath)
        {
            return resolvedPath.lexically_normal().string();
        }
    }

    IoResult<std::shared_ptr<const MeshData>> MeshLoader::load(const std::filesystem::path &resolvedPath)
    {
        const std::string key = cacheKey(resolvedPath);
        if (const auto it = cache_.find(key); it != cache_.end())
            return {it->second, IoError::None, {}};

        // TODO: STL（自研）/ OBJ（tinyobjloader）读取与归一化，成功后写回 cache_。
        return {std::nullopt, IoError::UnsupportedFormat, "mesh 加载尚未实现：" + key};
    }

    std::shared_ptr<const MeshData> MeshLoader::find(const std::filesystem::path &resolvedPath) const
    {
        const auto it = cache_.find(cacheKey(resolvedPath));
        return it != cache_.end() ? it->second : nullptr;
    }

    void MeshLoader::clear()
    {
        cache_.clear();
    }
}
