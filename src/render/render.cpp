#include "render.h"
#include "kinematics/Transform.h"
#include "ResourceLoader.h"
#include "Log.h"
// GLAD 必须先于 GLFW，并禁用 GLFW 自带 GL 头，避免与加载器冲突。
#define GLFW_INCLUDE_NONE
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <numbers>

namespace urdf_renderer::render
{
    namespace
    {
        // 深色背景，后续可挪到 SceneState 的显示设置里。
        constexpr float kClearColor[4] = {0.09f, 0.10f, 0.12f, 1.0f};

        constexpr float kPi = std::numbers::pi;
        constexpr float kHalfHeight = 0.5f; // 单位圆柱的 z 半高

        // 顶点格式统一为 position(3) + normal(3) + uv(2)，与 uploadMesh 的步长一致。
        constexpr int kFloatsPerVertex = 8;

        // uv 预留给纹理；网格、坐标轴等无纹理网格使用默认值即可。
        void appendVertex(std::vector<float> &vertices, const glm::vec3 &position,
                          const glm::vec3 &normal, const glm::vec2 &uv = glm::vec2(0.0f))
        {
            vertices.insert(vertices.end(), {position.x, position.y, position.z,
                                             normal.x, normal.y, normal.z,
                                             uv.x, uv.y});
        }

        // 着色器源码
        const char *kVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 a_position;
            layout(location = 1) in vec3 a_normal;
            layout(location = 2) in vec2 a_uv;
            uniform mat4 u_model;
            uniform mat4 u_view;
            uniform mat4 u_projection;
            uniform mat3 u_normal_matrix;     // transpose(inverse(mat3(model)))
            out vec3 v_world_pos;
            out vec3 v_normal;
            out vec2 v_uv;

            void main()
            {
                vec4 world = u_model * vec4(a_position, 1.0);
                v_world_pos = world.xyz;
                v_normal = u_normal_matrix * a_normal;
                v_uv = a_uv;
                gl_Position = u_projection * u_view * world;
            }
            )";

        const char *kFragmentShader = R"(
            #version 330 core
            in vec3 v_world_pos;
            in vec3 v_normal;
            in vec2 v_uv;                     // 预留：接入纹理后用于采样
            uniform vec4  u_color;            // 材质基色（漫反射反照率）
            uniform sampler2D u_texture;
            uniform bool  u_has_texture;
            uniform vec3  u_view_pos;
            uniform vec3  u_light_dir;        // 光的传播方向（世界空间）
            uniform float u_light_intensity;
            uniform float u_ambient;
            uniform float u_specular;
            uniform float u_shininess;
            out vec4 frag_color;

            void main()
            {
                vec3 N = normalize(v_normal);
                vec3 L = normalize(-u_light_dir);            // 指向光源
                vec3 V = normalize(u_view_pos - v_world_pos);
                vec3 H = normalize(L + V);

                float diff = max(dot(N, L), 0.0);
                float spec = diff > 0.0 ? pow(max(dot(N, H), 0.0), u_shininess) : 0.0;
                vec3 albedo = u_color.rgb;
                if (u_has_texture)
                    albedo = texture(u_texture, v_uv).rgb;
                vec3 lit = albedo * (u_ambient + u_light_intensity * diff);
                lit += vec3(1.0) * (u_specular * u_light_intensity * spec);
                frag_color = vec4(lit, u_color.a);
            }
         )";

        // 背景网格：quad 只提供世界坐标，线条完全由片元着色器按 xy 生成。
        const char *kGridVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 a_position;

            uniform mat4 u_model;
            uniform mat4 u_view;
            uniform mat4 u_projection;

            out vec3 v_world_pos;

            void main()
            {
                vec4 world = u_model * vec4(a_position, 1.0);
                v_world_pos = world.xyz;
                gl_Position = u_projection * u_view * world;
            }
            )";

        const char *kGridFragmentShader = R"(
            #version 330 core
            in vec3 v_world_pos;

            uniform vec3 u_camera_pos;      // 相机世界坐标
            uniform vec3 u_color_bg;        // 地面基色，与清屏色一致
            uniform vec3 u_color_fine;      // 细线颜色
            uniform vec3 u_color_coarse;    // 粗线颜色
            uniform float u_fade_start;     // 开始淡出的水平距离
            uniform float u_fade_end;       // 完全淡出的水平距离

            out vec4 frag_color;

            // 用导数归一化到像素尺度，线宽在远处也不会糊成一片。
            float gridLine(vec2 xy, float spacing, float thickness)
            {
                vec2 coord = xy / spacing;
                vec2 deriv = max(fwidth(coord), vec2(1e-5)); // 防 0
                vec2 dist = abs(fract(coord - 0.5) - 0.5) / deriv;
                float nearest = min(dist.x, dist.y);
                return 1.0 - smoothstep(0.0, thickness, nearest);
            }

            void main()
            {
                // 到相机的水平距离：远处淡出，避免地平线附近摩尔纹。
                float d = length(v_world_pos.xy - u_camera_pos.xy);
                float fade = 1.0 - smoothstep(u_fade_start, u_fade_end, d);
                if (fade <= 0.0)
                    discard; // 完全淡出的地方直接丢弃，省片元

                // 两种间距叠加：1m 细线、10m 粗线。
                float fine = gridLine(v_world_pos.xy, 1.0, 1.0);
                float coarse = gridLine(v_world_pos.xy, 10.0, 1.5);

                vec3 color = u_color_bg;
                color = mix(color, u_color_fine, fine * 0.35);
                color = mix(color, u_color_coarse, coarse);

                // 远处回到清屏色，quad 边界自然消失。
                frag_color = vec4(mix(u_color_bg, color, fade), 1.0);
            }
            )";

        // 世界坐标轴：无光照纯色线段，法线属性不参与计算。
        const char *kAxesVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 a_position;

            uniform mat4 u_model;
            uniform mat4 u_view;
            uniform mat4 u_projection;

            void main()
            {
                gl_Position = u_projection * u_view * u_model * vec4(a_position, 1.0);
            }
            )";

        const char *kAxesFragmentShader = R"(
            #version 330 core
            uniform vec4 u_color;
            out vec4 frag_color;

            void main()
            {
                frag_color = u_color;
            }
            )";

        // 编译/连接helper
        unsigned int compileShader(unsigned int type, const char *source)
        {
            const unsigned int shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);

            int ok = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (ok == GL_FALSE)
            {
                int len = 0;
                glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
                std::string log(static_cast<std::size_t>(len), '\0');
                glGetShaderInfoLog(shader, len, nullptr, log.data());
                glDeleteShader(shader);
                throw std::runtime_error("shader 编译失败:\n" + log);
            }
            return shader;
        }

        unsigned int linkProgram(const char *vsSrc, const char *fsSrc)
        {
            const unsigned int vs = compileShader(GL_VERTEX_SHADER, vsSrc);
            const unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);

            const unsigned int program = glCreateProgram();
            glAttachShader(program, vs);
            glAttachShader(program, fs);
            glLinkProgram(program);
            glDeleteShader(vs);
            glDeleteShader(fs);

            int ok = GL_FALSE;
            glGetProgramiv(program, GL_LINK_STATUS, &ok);
            if (ok == GL_FALSE)
            {
                int len = 0;
                glGetProgramiv(program, GL_INFO_LOG_LENGTH, &len);
                std::string log(static_cast<std::size_t>(len), '\0');
                glGetProgramInfoLog(program, len, nullptr, log.data());
                glDeleteProgram(program);
                throw std::runtime_error("shader 链接失败:\n" + log);
            }
            return program;
        }
    }

    Renderer::Renderer()
        : resourceLoader_(std::make_unique<io::ResourceLoader>())
    {
        // 上下文由 Window 先创建，App 的成员顺序保证了这里可以安全调用 GL。
        glClearColor(kClearColor[0], kClearColor[1], kClearColor[2], kClearColor[3]);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_MULTISAMPLE);
        glDepthFunc(GL_LESS);

        // URDF 的几何体（box/sphere/cylinder/mesh）按逆时针为正面。
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        createShaderProgram();
        createGridShaderProgram();
        createAxesShaderProgram();
        createBoxMesh();
        createSphereMesh();
        createCylinderMesh();
        createGridMesh();
        createAxesMesh();
    }

    Renderer::~Renderer()
    {
        auto destroy = [](MeshBuffers &mesh)
        {
            if (mesh.ebo)
                glDeleteBuffers(1, &mesh.ebo);
            if (mesh.vbo)
                glDeleteBuffers(1, &mesh.vbo);
            if (mesh.vao)
                glDeleteVertexArrays(1, &mesh.vao);
        };
        destroy(boxMesh_);
        destroy(sphereMesh_);
        destroy(cylinderMesh_);
        destroy(gridMesh_);
        destroy(axesMesh_);
        for (auto &[path, mesh] : meshCache_)
            if (mesh)
                destroy(*mesh);
        for (auto &[path, texture] : textureCache_)
            if (texture && texture->id)
                glDeleteTextures(1, &texture->id);
        if (program_)
            glDeleteProgram(program_);
        if (gridProgram_)
            glDeleteProgram(gridProgram_);
        if (axesProgram_)
            glDeleteProgram(axesProgram_);
    }

    void Renderer::createShaderProgram()
    {
        program_ = linkProgram(kVertexShader, kFragmentShader);
        uModel_ = glGetUniformLocation(program_, "u_model");
        uView_ = glGetUniformLocation(program_, "u_view");
        uProjection_ = glGetUniformLocation(program_, "u_projection");
        uColor_ = glGetUniformLocation(program_, "u_color");
        uNormalMatrix_ = glGetUniformLocation(program_, "u_normal_matrix");
        uViewPos_ = glGetUniformLocation(program_, "u_view_pos");
        uLightDir_ = glGetUniformLocation(program_, "u_light_dir");
        uLightIntensity_ = glGetUniformLocation(program_, "u_light_intensity");
        uAmbient_ = glGetUniformLocation(program_, "u_ambient");
        uSpecular_ = glGetUniformLocation(program_, "u_specular");
        uShininess_ = glGetUniformLocation(program_, "u_shininess");
        uTexture_ = glGetUniformLocation(program_, "u_texture");
        uHasTexture_ = glGetUniformLocation(program_, "u_has_texture");
    }

    void Renderer::createGridShaderProgram()
    {
        gridProgram_ = linkProgram(kGridVertexShader, kGridFragmentShader);
        gModel_ = glGetUniformLocation(gridProgram_, "u_model");
        gView_ = glGetUniformLocation(gridProgram_, "u_view");
        gProjection_ = glGetUniformLocation(gridProgram_, "u_projection");
        gCameraPos_ = glGetUniformLocation(gridProgram_, "u_camera_pos");
        gColorBg_ = glGetUniformLocation(gridProgram_, "u_color_bg");
        gColorFine_ = glGetUniformLocation(gridProgram_, "u_color_fine");
        gColorCoarse_ = glGetUniformLocation(gridProgram_, "u_color_coarse");
        gFadeStart_ = glGetUniformLocation(gridProgram_, "u_fade_start");
        gFadeEnd_ = glGetUniformLocation(gridProgram_, "u_fade_end");
    }

    void Renderer::createAxesShaderProgram()
    {
        axesProgram_ = linkProgram(kAxesVertexShader, kAxesFragmentShader);
        aModel_ = glGetUniformLocation(axesProgram_, "u_model");
        aView_ = glGetUniformLocation(axesProgram_, "u_view");
        aProjection_ = glGetUniformLocation(axesProgram_, "u_projection");
        aColor_ = glGetUniformLocation(axesProgram_, "u_color");
    }

    void Renderer::uploadMesh(const std::vector<float> &vertices, MeshBuffers &mesh)
    {
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);
        glBindVertexArray(mesh.vao);

        glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                     vertices.data(), GL_STATIC_DRAW);

        // 每个顶点 8 个 float：position(3) + normal(3) + uv(2)
        constexpr GLsizei stride = kFloatsPerVertex * static_cast<GLsizei>(sizeof(float));
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(6 * sizeof(float)));
        glEnableVertexAttribArray(2);

        glBindVertexArray(0);
        mesh.vertexCount = static_cast<int>(vertices.size() / kFloatsPerVertex);
    }

    void Renderer::uploadIndexedMesh(const io::MeshData &data, MeshBuffers &mesh)
    {
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);
        glGenBuffers(1, &mesh.ebo);
        glBindVertexArray(mesh.vao);

        glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(data.vertices.size() * sizeof(io::MeshVertex)),
                     data.vertices.data(), GL_STATIC_DRAW);

        // 与 uploadMesh 相同的 8 float 布局；MeshVertex 是紧密排列的 POD。
        constexpr GLsizei stride = kFloatsPerVertex * static_cast<GLsizei>(sizeof(float));
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(6 * sizeof(float)));
        glEnableVertexAttribArray(2);

        // EBO 在 VAO 绑定期间设置，索引缓冲的绑定会记录在 VAO 里。
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(data.indices.size() * sizeof(std::uint32_t)),
                     data.indices.data(), GL_STATIC_DRAW);

        glBindVertexArray(0);
        mesh.vertexCount = static_cast<int>(data.vertices.size());
        mesh.indexCount = static_cast<int>(data.indices.size());
    }

    void Renderer::createBoxMesh()
    {
        // 单位立方体（边长 1，范围 ±0.5）：按 6 个面循环生成，u×v=d 保证从盒外看是逆时针。
        std::vector<float> vertices;
        vertices.reserve(6 * 6 * kFloatsPerVertex); // 6 面 × 每面 2 三角形 × 3 顶点

        for (int axis = 0; axis < 3; ++axis)
        {
            for (const int sign : {-1, 1})
            {
                glm::vec3 d(0.0f);
                d[axis] = static_cast<float>(sign);

                // 循环取轴：x×y=z、y×z=x、z×x=y；负方向交换 u/v 得到 u×v=-d。
                glm::vec3 u(0.0f), v(0.0f);
                u[(axis + 1) % 3] = 1.0f;
                v[(axis + 2) % 3] = 1.0f;
                if (sign < 0)
                    std::swap(u, v);

                // 面中心 0.5·d，四角为 ±0.5·u ±0.5·v；a/b 从 -1 到 1，映射成 [0,1] 的面内 uv。
                auto corner = [&](float a, float b)
                {
                    return 0.5f * (d + a * u + b * v);
                };
                auto faceUV = [](float a, float b)
                {
                    return glm::vec2(0.5f * (a + 1.0f), 0.5f * (b + 1.0f));
                };

                appendVertex(vertices, corner(-1.0f, -1.0f), d, faceUV(-1.0f, -1.0f));
                appendVertex(vertices, corner(1.0f, -1.0f), d, faceUV(1.0f, -1.0f));
                appendVertex(vertices, corner(1.0f, 1.0f), d, faceUV(1.0f, 1.0f));
                appendVertex(vertices, corner(-1.0f, -1.0f), d, faceUV(-1.0f, -1.0f));
                appendVertex(vertices, corner(1.0f, 1.0f), d, faceUV(1.0f, 1.0f));
                appendVertex(vertices, corner(-1.0f, 1.0f), d, faceUV(-1.0f, 1.0f));
            }
        }
        uploadMesh(vertices, boxMesh_);
    }

    void Renderer::createSphereMesh()
    {
        constexpr int kStacks = 16; // 纬度分段：θ 从 0（+Z 极点）到 π（-Z 极点）
        constexpr int kSlices = 32; // 经度分段：φ 绕 Z 一周

        std::vector<float> vertices;
        vertices.reserve(kStacks * kSlices * 6 * kFloatsPerVertex);

        auto position = [](float theta, float phi)
        {
            return glm::vec3(std::sin(theta) * std::cos(phi),
                             std::sin(theta) * std::sin(phi),
                             std::cos(theta));
        };

        // 经度 φ 映射到 u、纬度 θ 映射到 v（+Z 极点 v=1，-Z 极点 v=0）。
        auto uv = [](float theta, float phi)
        {
            return glm::vec2(phi / (2.0f * kPi), 1.0f - theta / kPi);
        };

        for (int i = 0; i < kStacks; ++i)
        {
            const float theta0 = kPi * static_cast<float>(i) / kStacks;
            const float theta1 = kPi * static_cast<float>(i + 1) / kStacks;
            for (int j = 0; j < kSlices; ++j)
            {
                const float phi0 = 2.0f * kPi * static_cast<float>(j) / kSlices;
                const float phi1 = 2.0f * kPi * static_cast<float>(j + 1) / kSlices;

                const glm::vec3 a = position(theta0, phi0);
                const glm::vec3 b = position(theta1, phi0);
                const glm::vec3 c = position(theta1, phi1);
                const glm::vec3 d = position(theta0, phi1);

                // 单位球上位置即法线；这个顶点顺序从球外看是逆时针。
                appendVertex(vertices, a, a, uv(theta0, phi0));
                appendVertex(vertices, b, b, uv(theta1, phi0));
                appendVertex(vertices, c, c, uv(theta1, phi1));
                appendVertex(vertices, a, a, uv(theta0, phi0));
                appendVertex(vertices, c, c, uv(theta1, phi1));
                appendVertex(vertices, d, d, uv(theta0, phi1));
            }
        }

        uploadMesh(vertices, sphereMesh_);
    }

    void Renderer::createCylinderMesh()
    {
        constexpr int kSegments = 32;

        std::vector<float> vertices;
        vertices.reserve(kSegments * 12 * kFloatsPerVertex); // 每段：侧面 6 + 两个盖各 3

        auto ring = [](float phi)
        {
            return glm::vec3(std::cos(phi), std::sin(phi), 0.0f);
        };

        // 端盖按圆形平面映射：单位圆 → [0,1]²，圆心为 (0.5, 0.5)。
        auto capUV = [](const glm::vec3 &p)
        {
            return glm::vec2(0.5f * p.x + 0.5f, 0.5f * p.y + 0.5f);
        };

        for (int j = 0; j < kSegments; ++j)
        {
            const float phi0 = 2.0f * kPi * static_cast<float>(j) / kSegments;
            const float phi1 = 2.0f * kPi * static_cast<float>(j + 1) / kSegments;

            const glm::vec3 n0 = ring(phi0); // 侧面法线沿径向
            const glm::vec3 n1 = ring(phi1);
            const glm::vec3 b0(n0.x, n0.y, -kHalfHeight);
            const glm::vec3 b1(n1.x, n1.y, -kHalfHeight);
            const glm::vec3 t0(n0.x, n0.y, kHalfHeight);
            const glm::vec3 t1(n1.x, n1.y, kHalfHeight);

            // 侧面：b0 → b1 → t1 → t0，从圆柱外看是逆时针；u 沿圆周、v 沿高度。
            const glm::vec2 uv0(phi0 / (2.0f * kPi), 0.0f);
            const glm::vec2 uv1(phi1 / (2.0f * kPi), 0.0f);
            const glm::vec2 uv0_top(uv0.x, 1.0f);
            const glm::vec2 uv1_top(uv1.x, 1.0f);

            appendVertex(vertices, b0, n0, uv0);
            appendVertex(vertices, b1, n1, uv1);
            appendVertex(vertices, t1, n1, uv1_top);
            appendVertex(vertices, b0, n0, uv0);
            appendVertex(vertices, t1, n1, uv1_top);
            appendVertex(vertices, t0, n0, uv0_top);

            // 底面法线 -Z：中心 → 下一段 → 当前段。
            appendVertex(vertices, glm::vec3(0.0f, 0.0f, -kHalfHeight), glm::vec3(0.0f, 0.0f, -1.0f),
                         glm::vec2(0.5f, 0.5f));
            appendVertex(vertices, b1, glm::vec3(0.0f, 0.0f, -1.0f), capUV(b1));
            appendVertex(vertices, b0, glm::vec3(0.0f, 0.0f, -1.0f), capUV(b0));

            // 顶面法线 +Z：中心 → 当前段 → 下一段。
            appendVertex(vertices, glm::vec3(0.0f, 0.0f, kHalfHeight), glm::vec3(0.0f, 0.0f, 1.0f),
                         glm::vec2(0.5f, 0.5f));
            appendVertex(vertices, t0, glm::vec3(0.0f, 0.0f, 1.0f), capUV(t0));
            appendVertex(vertices, t1, glm::vec3(0.0f, 0.0f, 1.0f), capUV(t1));
        }

        uploadMesh(vertices, cylinderMesh_);
    }

    const Renderer::MeshBuffers *Renderer::createMesh(const std::filesystem::path &resolvedPath)
    {
        const std::string key = resolvedPath.lexically_normal().string();
        if (const auto it = meshCache_.find(key); it != meshCache_.end())
            return it->second.get(); // 失败时为 nullptr

        const auto result = resourceLoader_->loadMesh(resolvedPath);
        if (!result.ok())
        {
            spdlog::warn("mesh 加载失败: {} ({})", key, result.message);
            meshCache_.emplace(key, nullptr); // 记住失败，避免每帧重试
            return nullptr;
        }

        auto buffers = std::make_unique<MeshBuffers>();
        uploadIndexedMesh(**result.value, *buffers);
        return meshCache_.emplace(key, std::move(buffers)).first->second.get();
    }

    // 生成背景网格：复用统一顶点布局，法线与 uv 对网格着色器没有意义，占位即可。
    void Renderer::createGridMesh()
    {
        constexpr float kHalf = 100.0f; // ±100m
        const glm::vec3 up(0.0f, 0.0f, 1.0f);

        const glm::vec3 a(-kHalf, -kHalf, 0.0f);
        const glm::vec3 b(kHalf, -kHalf, 0.0f);
        const glm::vec3 c(kHalf, kHalf, 0.0f);
        const glm::vec3 d(-kHalf, kHalf, 0.0f);

        std::vector<float> vertices;
        vertices.reserve(6 * kFloatsPerVertex);

        // 两个三角形，从 +Z 方向看逆时针，与背面剔除设置一致。
        appendVertex(vertices, a, up);
        appendVertex(vertices, b, up);
        appendVertex(vertices, c, up);
        appendVertex(vertices, a, up);
        appendVertex(vertices, c, up);
        appendVertex(vertices, d, up);

        uploadMesh(vertices, gridMesh_);
    }

    // 三根轴线各一条线段，复用统一顶点布局，法线与 uv 填 0（轴着色器不读取）。
    void Renderer::createAxesMesh()
    {
        const glm::vec3 origin(0.0f);
        const glm::vec3 no_normal(0.0f);

        std::vector<float> vertices;
        vertices.reserve(3 * 2 * kFloatsPerVertex);

        appendVertex(vertices, origin, no_normal);
        appendVertex(vertices, glm::vec3(scene::kAxisLength, 0.0f, 0.0f), no_normal);
        appendVertex(vertices, origin, no_normal);
        appendVertex(vertices, glm::vec3(0.0f, scene::kAxisLength, 0.0f), no_normal);
        appendVertex(vertices, origin, no_normal);
        appendVertex(vertices, glm::vec3(0.0f, 0.0f, scene::kAxisLength), no_normal);

        uploadMesh(vertices, axesMesh_);
    }

    const Renderer::TextureBuffers *Renderer::createTexture(const std::filesystem::path &resolvedPath)
    {
        const std::string key = resolvedPath.lexically_normal().string();
        if (const auto it = textureCache_.find(key); it != textureCache_.end())
            return it->second.get(); // 失败时为 nullptr

        const auto result = resourceLoader_->loadImage(resolvedPath);
        if (!result.ok())
        {
            spdlog::warn("Texture 加载失败: {} ({})", key, result.message);
            textureCache_.emplace(key, nullptr);
            return nullptr;
        }

        const io::ImageData &image = **result.value;

        auto buffers = std::make_unique<TextureBuffers>();
        GLint prevUnit = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &prevUnit); // 记录原来的激活单元
        glActiveTexture(GL_TEXTURE0);                // 显式用 0 号
        glGenTextures(1, &buffers->id);
        glBindTexture(GL_TEXTURE_2D, buffers->id);
        // URDF 纹理按 UV 平铺，超出 [0,1] 的部分重复采样。
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        // ImageLoader 已统一为 RGBA8、原点左下，直接上传即可。
        // 颜色贴图用 sRGB 内部格式，采样后自动转到线性空间，光照计算才正确。
        const GLenum internalFormat = image.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, image.width, image.height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(prevUnit);    
        buffers->width = image.width;
        buffers->height = image.height;

        return textureCache_.emplace(key, std::move(buffers)).first->second.get();
    }
    void Renderer::drawGrid(const glm::mat4 &view, const glm::mat4 &projection,
                            const glm::vec3 &camera_pos, float ground_z)
    {
        glUseProgram(gridProgram_);

        // quad 顶点固定在 z=0，整体平移到模型包围盒的最低点；
        // 片元着色器用世界 xy 生成线条，所以水平图案不受平移影响。
        const glm::mat4 model =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, ground_z));
        glUniformMatrix4fv(gModel_, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(gView_, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(gProjection_, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3f(gCameraPos_, camera_pos.x, camera_pos.y, camera_pos.z);
        glUniform3f(gColorBg_, kClearColor[0], kClearColor[1], kClearColor[2]);
        glUniform3f(gColorFine_, 0.32f, 0.34f, 0.38f);
        glUniform3f(gColorCoarse_, 0.48f, 0.51f, 0.56f);
        glUniform1f(gFadeStart_, 15.0f);
        glUniform1f(gFadeEnd_, 40.0f);

        // 与实体共面（比如底座贴地）时让网格略微后退，避免 z-fighting。
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);

        glBindVertexArray(gridMesh_.vao);
        glDrawArrays(GL_TRIANGLES, 0, gridMesh_.vertexCount);
        glBindVertexArray(0);

        glDisable(GL_POLYGON_OFFSET_FILL);
        glUseProgram(program_); // 交还给实体绘制
    }

    void Renderer::drawAxes(const glm::mat4 &view, const glm::mat4 &projection)
    {
        glUseProgram(axesProgram_);
        glUniformMatrix4fv(aModel_, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
        glUniformMatrix4fv(aView_, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(aProjection_, 1, GL_FALSE, glm::value_ptr(projection));

        // X 红、Y 绿、Z 蓝，与 RViz / Blender 的惯例一致。
        const glm::vec4 colors[3] = {
            {0.92f, 0.25f, 0.25f, 1.0f},
            {0.30f, 0.85f, 0.35f, 1.0f},
            {0.30f, 0.50f, 1.00f, 1.0f}};

        glLineWidth(2.0f); // 部分驱动会钳制到 1px，属平台差异
        glBindVertexArray(axesMesh_.vao);
        for (int axis = 0; axis < 3; ++axis)
        {
            glUniform4fv(aColor_, 1, glm::value_ptr(colors[axis]));
            glDrawArrays(GL_LINES, axis * 2, 2);
        }
        glBindVertexArray(0);
        glLineWidth(1.0f);

        glUseProgram(program_); // 交还给实体绘制
    }

    void Renderer::draw(const core::RobotModel &model,
                        const scene::SceneState &state,
                        const std::unordered_map<std::string, glm::dmat4> &world_transforms)
    {
        // 帧缓冲尺寸每帧查询：窗口缩放与高 DPI 下不能沿用创建时的尺寸。
        int width = 0;
        int height = 0;
        if (GLFWwindow *window = glfwGetCurrentContext(); window != nullptr)
        {
            glfwGetFramebufferSize(window, &width, &height);
            glViewport(0, 0, width, height);
        }
        // 宽高声明在 if 外，投影矩阵才能按真实纵横比计算。
        const float aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // URDF 是 Z-up；相机可交互
        const scene::OrbitCamera &cam = state.camera;
        const glm::vec3 eye = scene::orbitEye(cam);
        const glm::mat4 view = glm::lookAt(
            eye,
            cam.target,
            glm::vec3(0.0f, 0.0f, 1.0f)); // up
        const glm::mat4 projection = glm::perspective(
            glm::radians(45.0f), aspect, 0.01f, 500.0f); // far 需大于相机最大距离 100m

        // 先铺地面网格与坐标轴（各自切换着色器后会切回），再画机器人。
        if (state.showGrid)
            drawGrid(view, projection, eye, state.groundZ);
        if (state.showAxes)
            drawAxes(view, projection);

        glUseProgram(program_);
        glUniformMatrix4fv(uView_, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProjection_, 1, GL_FALSE, glm::value_ptr(projection));

        // 世界空间 Blinn-Phong：由方位角/仰角换算光的传播方向（指向被照物体）。
        const float az = glm::radians(state.lightAzimuth);
        const float el = glm::radians(state.lightElevation);
        const glm::vec3 toLight(std::cos(el) * std::cos(az),
                                std::cos(el) * std::sin(az),
                                std::sin(el));
        glUniform3f(uViewPos_, eye.x, eye.y, eye.z);
        glUniform3f(uLightDir_, -toLight.x, -toLight.y, -toLight.z);
        glUniform1f(uLightIntensity_, state.lightIntensity);
        glUniform1f(uAmbient_, state.ambient);
        glUniform1f(uSpecular_, state.specular);
        glUniform1f(uShininess_, state.shininess);

        if (state.showVisual)
        {
            for (const auto &[link_name, link] : model.links)
            {
                const auto it = world_transforms.find(link_name);
                if (it == world_transforms.end())
                    continue;

                for (const core::Visual &visual : link.visuals)
                {
                    // T_world(link) · T_link->geometry
                    const glm::dmat4 T_geom =
                        it->second * core::kinematics::originToT(visual.origin);
                    glm::mat4 model_mat(T_geom); // double → float

                    // 每种几何体都准备一份单位尺寸网格，这里只选网格与缩放。
                    const MeshBuffers *mesh = nullptr;
                    glm::vec3 scale(1.0f);

                    switch (core::getGeometryType(visual.geometry))
                    {
                    case core::Geomtype::Box:
                    {
                        const auto &box = std::get<core::BoxGeometry>(visual.geometry.shape);
                        mesh = &boxMesh_;
                        scale = glm::vec3(box.size); // 单位立方体按三边尺寸缩放
                        break;
                    }
                    case core::Geomtype::Sphere:
                    {
                        const auto &sphere = std::get<core::SphereGeometry>(visual.geometry.shape);
                        mesh = &sphereMesh_;
                        scale = glm::vec3(static_cast<float>(sphere.radius));
                        break;
                    }
                    case core::Geomtype::Cylinder:
                    {
                        const auto &cylinder =
                            std::get<core::CylinderGeometry>(visual.geometry.shape);
                        mesh = &cylinderMesh_;
                        scale = glm::vec3(static_cast<float>(cylinder.radius),
                                          static_cast<float>(cylinder.radius),
                                          static_cast<float>(cylinder.length));
                        break;
                    }
                    case core::Geomtype::Mesh:
                    {
                        const auto &mesh_geom = std::get<core::MeshGeometry>(visual.geometry.shape);
                        mesh = createMesh(mesh_geom.resolved);
                        if (mesh == nullptr)
                            continue; // 文件缺失或解析失败：跳过该 visual
                        scale = glm::vec3(mesh_geom.scale);
                        break;
                    }
                    }

                    model_mat = glm::scale(model_mat, scale);
                    glUniformMatrix4fv(uModel_, 1, GL_FALSE, glm::value_ptr(model_mat));
                    // 非等比缩放（如圆柱半径≠长度）必须用法线矩阵，直接用 mat3(model) 会把法线拉歪。
                    const glm::mat3 normal_mat =
                        glm::mat3(glm::transpose(glm::inverse(model_mat)));
                    glUniformMatrix3fv(uNormalMatrix_, 1, GL_FALSE, glm::value_ptr(normal_mat));
                    const glm::vec4 color(visual.material.color.rgba);
                    glUniform4fv(uColor_, 1, glm::value_ptr(color));

                    // 有纹理用纹理；加载失败或没有纹理时回退到材质颜色。
                    const TextureBuffers *texture = nullptr;
                    if (visual.material.texture)
                        texture = createTexture(visual.material.texture->path);
                    glActiveTexture(GL_TEXTURE0);
                    if (texture != nullptr)
                    {
                        glBindTexture(GL_TEXTURE_2D, texture->id);
                        glUniform1i(uTexture_, 0);
                        glUniform1i(uHasTexture_, 1);
                    }
                    else
                    {
                        glBindTexture(GL_TEXTURE_2D, 0);
                        glUniform1i(uHasTexture_, 0);
                    }

                    glBindVertexArray(mesh->vao);
                    if (mesh->indexCount > 0)
                        glDrawElements(GL_TRIANGLES, mesh->indexCount, GL_UNSIGNED_INT, nullptr);
                    else
                        glDrawArrays(GL_TRIANGLES, 0, mesh->vertexCount);
                }
            }
        }

        glBindVertexArray(0);
        glUseProgram(0);
    }
}
