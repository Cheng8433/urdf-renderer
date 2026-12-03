#include "ImageLoader.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <system_error>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION

#define STBI_FAILURE_USERMSG
#include "stb_image.h"

namespace urdf_renderer::io
{
    namespace
    {
        std::string cacheKey(const std::filesystem::path &resolvedPath)
        {
            return resolvedPath.lexically_normal().string();
        }

        // stb 解码出的像素原点在左上，这里翻转成 GL 约定的原点左下。
        std::vector<std::uint8_t> flipVertically(const unsigned char *pixels, int width, int height)
        {
            const auto rowBytes = static_cast<std::size_t>(width) * 4;
            std::vector<std::uint8_t> flipped(static_cast<std::size_t>(height) * rowBytes);
            for (int y = 0; y < height; ++y)
            {
                std::memcpy(flipped.data() + static_cast<std::size_t>(height - 1 - y) * rowBytes,
                            pixels + static_cast<std::size_t>(y) * rowBytes,
                            rowBytes);
            }
            return flipped;
        }
    }

    IoResult<std::shared_ptr<const ImageData>> ImageLoader::load(const std::filesystem::path &resolvedPath)
    {
        const std::string key = cacheKey(resolvedPath);
        if (const auto it = cache_.find(key); it != cache_.end())
            return {it->second, IoError::None, {}};

        const std::string display = resolvedPath.string();
        std::error_code ec;
        const bool exists = std::filesystem::exists(resolvedPath, ec);
        if (ec)
            return {std::nullopt, IoError::Unreadable, display + "：" + ec.message()};
        if (!exists)
            return {std::nullopt, IoError::NotFound, display + "：文件不存在"};
        if (!std::filesystem::is_regular_file(resolvedPath, ec))
            return {std::nullopt, IoError::Unreadable, display + "：不是普通文件"};

        // 读入内存再交给 stb：stbi_load 内部用窄字符 fopen，Windows 上非 ASCII 路径会失败；
        // ifstream 的 path 重载在 MinGW 与 MSVC 上都按宽字符打开，路径安全。
        std::ifstream file(resolvedPath, std::ios::binary | std::ios::ate);
        if (!file)
            return {std::nullopt, IoError::Unreadable, display + "：无法打开"};
        const std::streamoff size = file.tellg();
        if (size <= 0)
            return {std::nullopt, IoError::ParseFailed, display + "：文件为空"};
        if (static_cast<std::uintmax_t>(size) > static_cast<std::uintmax_t>(std::numeric_limits<int>::max()))
            return {std::nullopt, IoError::ParseFailed, display + "：文件过大"};
        file.seekg(0, std::ios::beg);
        std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
        if (!file.read(reinterpret_cast<char *>(bytes.data()), size))
            return {std::nullopt, IoError::Unreadable, display + "：读取失败"};

        int width = 0;
        int height = 0;
        int sourceChannels = 0;
        // desired_channels=4：无论源文件是灰度、RGB 还是带 alpha，统一输出 RGBA8。
        unsigned char *decoded = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()),
                                                       &width, &height, &sourceChannels, 4);
        if (decoded == nullptr || width <= 0 || height <= 0)
        {
            const char *reason = stbi_failure_reason();
            return {std::nullopt, IoError::ParseFailed,
                    display + "：解码失败" + (reason ? std::string("（") + reason + "）" : "")};
        }

        auto image = std::make_shared<ImageData>();
        image->width = width;
        image->height = height;
        image->channels = 4;
        image->pixels = flipVertically(decoded, width, height);
        stbi_image_free(decoded);

        cache_[key] = image;
        return {image, IoError::None, {}};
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
