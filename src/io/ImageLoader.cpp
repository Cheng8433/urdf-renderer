#include "ImageLoader.h"

namespace urdf_renderer::io
{
    namespace
    {
        std::string cacheKey(const std::filesystem::path &resolvedPath)
        {
            return resolvedPath.lexically_normal().string();
        }
    }

    IoResult<std::shared_ptr<const ImageData>> ImageLoader::load(const std::filesystem::path &resolvedPath)
    {
        const std::string key = cacheKey(resolvedPath);
        if (const auto it = cache_.find(key); it != cache_.end())
            return {it->second, IoError::None, {}};

        // TODO: stb_image 解码、转 RGBA8、统一原点在左下，成功后写回 cache_。
        return {std::nullopt, IoError::UnsupportedFormat, "贴图加载尚未实现：" + key};
    }

    std::shared_ptr<const ImageData> ImageLoader::find(const std::filesystem::path &resolvedPath) const
    {
        const auto it = cache_.find(cacheKey(resolvedPath));
        return it != cache_.end() ? it->second : nullptr;
    }

    void ImageLoader::clear()
    {
        cache_.clear();
    }
}
