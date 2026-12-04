#pragma once

#include "ImageLoader.h"
#include "MeshLoader.h"
#include "IoTypes.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace urdf_renderer::io
{
    // URDF 引用的外部资源统一入口：组合两个专用 loader 负责网格/图片的加载与缓存，
    // 另提供图片写出（截图落盘）。只接收 core 已解析好的绝对路径。
    class ResourceManager
    {
    public:
        IoResult<std::shared_ptr<const MeshData>> loadMesh(const std::filesystem::path &resolvedPath);
        IoResult<std::shared_ptr<const ImageData>> loadImage(const std::filesystem::path &resolvedPath);

        std::shared_ptr<const MeshData> findMesh(const std::filesystem::path &resolvedPath) const;
        std::shared_ptr<const ImageData> findImage(const std::filesystem::path &resolvedPath) const;

        // 把 RGBA8 像素（行序原点左下，GL 约定）写成 PNG。
        // 成功返回 true；失败返回 false，并在 error 非空时写入原因。
        bool saveImage(const std::filesystem::path &path, int width, int height,
                       const std::uint8_t *rgba, std::string *error = nullptr) const;

        void clear(); // 模型重载时清空两个缓存

    private:
        MeshLoader meshLoader_;
        ImageLoader imageLoader_;
    };
}
