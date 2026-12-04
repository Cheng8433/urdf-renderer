#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace urdf_renderer::io
{
    // 把 RGBA8 像素写成 PNG 文件。
    // pixels 的行序原点在左下（GL 约定，与 ImageData 一致），内部会翻转为 PNG 的左上原点。
    // 成功返回 true；失败返回 false，并在 error 非空时写入原因。
    bool savePng(const std::filesystem::path &path, int width, int height,
                 const std::uint8_t *rgba, std::string *error = nullptr);
}
