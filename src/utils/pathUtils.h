#pragma once

#include <filesystem>
#include <string>

namespace urdf_renderer::utils
{
    // 把 path 转成 UTF-8 字符串，供 Assimp / 第三方 C 接口在 Windows 上打开含非 ASCII 字符的路径。
    std::string pathToUtf8(const std::filesystem::path &path);
}
