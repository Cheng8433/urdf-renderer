#include "ImageWriter.h"

#include <cstddef>
#include <cstring>
#include <fstream>
#include <utility>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace urdf_renderer::io
{
    namespace
    {
        void setError(std::string *error, std::string message)
        {
            if (error != nullptr)
                *error = std::move(message);
        }

        // GL 原点左下 → PNG 左上。
        std::vector<std::uint8_t> flipVertically(const std::uint8_t *pixels, int width, int height)
        {
            const auto rowBytes = static_cast<std::size_t>(width) * 4;
            std::vector<std::uint8_t> flipped(static_cast<std::size_t>(height) * rowBytes);
            for (int y = 0; y < height; ++y)
            {
                std::memcpy(flipped.data() + static_cast<std::size_t>(height - 1 - y) * rowBytes,
                            pixels + static_cast<std::size_t>(y) * rowBytes, rowBytes);
            }
            return flipped;
        }
    }

    bool savePng(const std::filesystem::path &path, int width, int height,
                 const std::uint8_t *rgba, std::string *error)
    {
        if (error != nullptr)
            error->clear();
        if (width <= 0 || height <= 0)
        {
            setError(error, "保存 PNG 失败：宽高必须为正");
            return false;
        }
        if (rgba == nullptr)
        {
            setError(error, "保存 PNG 失败：像素数据为空");
            return false;
        }

        const std::vector<std::uint8_t> flipped = flipVertically(rgba, width, height);
        const int stride = width * 4;
        int pngSize = 0;
        unsigned char *png = stbi_write_png_to_mem(flipped.data(), stride, width, height, 4, &pngSize); 
        if (png == nullptr || pngSize <= 0)
        {
            setError(error, "保存 PNG 失败：编码失败");
            if (png != nullptr)
                STBIW_FREE(png);
            return false;
        }

        // stb 写文件内部用窄字符 fopen，Windows 上非 ASCII 路径会失败；
        // 先编码到内存，再用 ofstream 的 path 重载按宽字符写出（与 ImageLoader 的读取对称）。
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (file)
            file.write(reinterpret_cast<const char *>(png), pngSize);
        const bool written = static_cast<bool>(file);
        STBIW_FREE(png);

        if (!written)
        {
            setError(error, "保存 PNG 失败：无法写入 " + path.string());
            return false;
        }
        return true;
    }
}
