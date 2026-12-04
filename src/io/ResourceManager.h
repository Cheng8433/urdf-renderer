#pragma once

#include "ImageLoader.h"
#include "MeshLoader.h"
#include "IoTypes.h"

#include <filesystem>
#include <memory>

namespace urdf_renderer::io
{
    // URDF 引用的外部资源统一入口：组合两个专用 loader 负责网格/图片的加载与缓存。
    // 只接收 core 已解析好的绝对路径。
    class ResourceManager
    {
    public:
        IoResult<std::shared_ptr<const MeshData>> loadMesh(const std::filesystem::path &resolvedPath);
        IoResult<std::shared_ptr<const ImageData>> loadImage(const std::filesystem::path &resolvedPath);

        std::shared_ptr<const MeshData> findMesh(const std::filesystem::path &resolvedPath) const;
        std::shared_ptr<const ImageData> findImage(const std::filesystem::path &resolvedPath) const;

        void clear(); // 模型重载时清空两个缓存

    private:
        MeshLoader meshLoader_;
        ImageLoader imageLoader_;
    };
}
