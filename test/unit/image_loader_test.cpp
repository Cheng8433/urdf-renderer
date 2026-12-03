#include "ImageLoader.h"
#include "urdf_unit_test_config.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>

namespace urdf_renderer::io
{
    namespace
    {
        std::filesystem::path assetPath(const char *relative)
        {
            return std::filesystem::path(URDF_ASSETS_DIR) / relative;
        }

        std::filesystem::path tempPath(const char *fileName)
        {
            return std::filesystem::temp_directory_path() / fileName;
        }

        std::array<int, 4> rgbaAt(const ImageData &image, int x, int y)
        {
            const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                                        static_cast<std::size_t>(x)) * 4;
            return {image.pixels[offset], image.pixels[offset + 1],
                    image.pixels[offset + 2], image.pixels[offset + 3]};
        }

        // 2x2 RGBA PNG，文件内自上而下：上排 红/绿，下排 蓝/白。
        constexpr std::array<std::uint8_t, 82> kPng2x2{
            137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 2, 0, 0, 0, 2, 8, 6, 0, 0, 0,
            114, 182, 13, 36, 0, 0, 0, 25, 73, 68, 65, 84, 120, 218, 5, 193, 1, 13, 0, 0, 12, 195, 32, 150, 220, 191,
            229, 30, 68, 210, 77, 194, 3, 62, 255, 6, 0, 19, 49, 59, 121, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96,
            130};
    }

    TEST(ImageLoaderTest, LoadPngConvertsToRgba8AndCaches)
    {
        ImageLoader loader;
        const auto path = assetPath("models/urdf_tutorial/meshes/l_finger_color.png");
        const auto result = loader.load(path);

        ASSERT_TRUE(result.ok()) << result.message;
        ASSERT_TRUE(result.value);
        const ImageData &image = **result.value;
        EXPECT_EQ(image.width, 1024);
        EXPECT_EQ(image.height, 1024);
        EXPECT_EQ(image.channels, 4);
        EXPECT_EQ(image.pixels.size(), static_cast<std::size_t>(image.width) * image.height * 4);
        EXPECT_TRUE(image.srgb);
        EXPECT_EQ(image.pixels[3], 255); // 灰度源图也补满 alpha

        // 第二次取的是同一份缓存数据。
        EXPECT_EQ(loader.find(path), *result.value);
    }

    TEST(ImageLoaderTest, MissingFileReportsNotFound)
    {
        ImageLoader loader;
        const auto path = assetPath("models/not_a_real_texture.png");
        const auto result = loader.load(path);

        EXPECT_FALSE(result.ok());
        EXPECT_EQ(result.error, IoError::NotFound);
        EXPECT_EQ(loader.find(path), nullptr);
    }

    TEST(ImageLoaderTest, CorruptFileIsRejectedAndNotCached)
    {
        const auto path = tempPath("urdf_renderer_corrupt_image.png");
        {
            std::ofstream out(path, std::ios::binary);
            out << "not an image";
        }

        ImageLoader loader;
        const auto result = loader.load(path);
        std::filesystem::remove(path);

        EXPECT_FALSE(result.ok());
        EXPECT_EQ(result.error, IoError::ParseFailed);
        EXPECT_EQ(loader.find(path), nullptr);
    }

    TEST(ImageLoaderTest, FlipRowOrderToBottomLeftOrigin)
    {
        const auto path = tempPath("urdf_renderer_2x2.png");
        {
            std::ofstream out(path, std::ios::binary);
            out.write(reinterpret_cast<const char *>(kPng2x2.data()), static_cast<std::streamsize>(kPng2x2.size()));
        }

        ImageLoader loader;
        const auto result = loader.load(path);
        std::filesystem::remove(path);

        ASSERT_TRUE(result.ok()) << result.message;
        const ImageData &image = **result.value;
        ASSERT_EQ(image.width, 2);
        ASSERT_EQ(image.height, 2);
        ASSERT_EQ(image.pixels.size(), 16u);

        // 原点左下：第 0 行来自原图下排（蓝、白），第 1 行来自原图上排（红、绿）。
        EXPECT_EQ(rgbaAt(image, 0, 0), (std::array<int, 4>{0, 0, 255, 255}));
        EXPECT_EQ(rgbaAt(image, 1, 0), (std::array<int, 4>{255, 255, 255, 255}));
        EXPECT_EQ(rgbaAt(image, 0, 1), (std::array<int, 4>{255, 0, 0, 255}));
        EXPECT_EQ(rgbaAt(image, 1, 1), (std::array<int, 4>{0, 255, 0, 255}));
    }

    TEST(ImageLoaderTest, LoadsFromNonAsciiPath)
    {
        const auto source = assetPath("models/urdf_tutorial/meshes/l_finger_color.png");
        const auto dir = std::filesystem::temp_directory_path() / "urdf_renderer_贴图测试";
        const auto path = dir / "像素.png";

        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        ASSERT_FALSE(ec) << ec.message();
        std::filesystem::copy_file(source, path, std::filesystem::copy_options::overwrite_existing, ec);
        ASSERT_FALSE(ec) << ec.message();

        ImageLoader loader;
        const auto result = loader.load(path);
        std::filesystem::remove_all(dir, ec);

        ASSERT_TRUE(result.ok()) << result.message;
        EXPECT_EQ((*result.value)->width, 1024);
    }
}
