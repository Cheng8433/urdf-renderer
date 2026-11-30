#pragma once

#include "IoTypes.h"

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

namespace urdf_renderer::io
{
    // 负责贴图文件的解码与缓存：stb_image 解码后统一转 RGBA8，并按绝对路径缓存。
    class ImageLoader
    {
    public:
        // 命中缓存直接返回；失败时不写缓存。返回共享所有权，缓存清空后数据仍可安全使用。
        IoResult<std::shared_ptr<const ImageData>> load(const std::filesystem::path &resolvedPath);

        // 只查缓存，不触发加载；未命中返回 nullptr。
        std::shared_ptr<const ImageData> find(const std::filesystem::path &resolvedPath) const;

        void clear();

    private:
        std::unordered_map<std::string, std::shared_ptr<const ImageData>> cache_;
    };
}
