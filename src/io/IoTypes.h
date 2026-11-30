#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

namespace urdf_renderer::io
{
    enum class IoError
    {
        None,
        NotFound,
        Unreadable,
        UnsupportedFormat,
        ParseFailed,
        EmptyMesh,
    };

    // 一次资源加载的结果：成功时 value 有值，失败时 error/message 说明原因。
    template <typename T>
    struct IoResult
    {
        std::optional<T> value;
        IoError error{IoError::None};
        std::string message;

        bool ok() const { return value.has_value(); }
    };

    struct MeshVertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 uv;
    };

    static_assert(sizeof(MeshVertex) == 8 * sizeof(float), "MeshVertex 不应有 padding");

    // CPU 侧三角网格：loader 保证两件事——三角化后每 3 个索引一个三角形，
    // normal/uv 默认填充（缺法线则生成，缺 UV 填 0）；单位米、Z-up。
    struct MeshData
    {
        std::vector<MeshVertex> vertices;   // 顶点池
        std::vector<std::uint32_t> indices; // 三角形索引，size() 是 3 的倍数
    };

    struct ImageData
    {
        int width{0};
        int height{0};
        int channels{0};
        std::vector<std::uint8_t> pixels; // 统一转 RGBA8，原点在左下（GL 约定）
        bool srgb{true};                  // 颜色贴图为 true，法线/遮罩贴图 false
    };
}
