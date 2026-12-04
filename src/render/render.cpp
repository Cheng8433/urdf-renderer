#include "render.h"
#include "PrimitiveMeshes.h"
#include "ShaderSources.h"
#include "kinematics/Transform.h"
#include "ResourceManager.h"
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
#include <vector>

namespace urdf_renderer::render
{
    namespace
    {
        // 深色背景，后续可挪到 SceneState 的显示设置里。
        constexpr float kClearColor[4] = {0.09f, 0.10f, 0.12f, 1.0f};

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

    Renderer::Renderer(io::ResourceManager &resources)
        : resources_(resources)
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
        program_ = linkProgram(shaders::kEntityVertexShader, shaders::kEntityFragmentShader);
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
        gridProgram_ = linkProgram(shaders::kGridVertexShader, shaders::kGridFragmentShader);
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
        axesProgram_ = linkProgram(shaders::kAxesVertexShader, shaders::kAxesFragmentShader);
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

        configureVertexLayout();

        glBindVertexArray(0);
        mesh.vertexCount = static_cast<int>(vertices.size() / kFloatsPerVertex);
    }

    // 调用前需绑定目标 VAO 与 GL_ARRAY_BUFFER；索引缓冲的绑定不在这里做。
    void Renderer::configureVertexLayout()
    {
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
        configureVertexLayout();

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
        uploadMesh(primitives::box(), boxMesh_);
    }

    void Renderer::createSphereMesh()
    {
        uploadMesh(primitives::sphere(), sphereMesh_);
    }

    void Renderer::createCylinderMesh()
    {
        uploadMesh(primitives::cylinder(), cylinderMesh_);
    }

    const Renderer::MeshBuffers *Renderer::createMesh(const std::filesystem::path &resolvedPath)
    {
        const std::string key = resolvedPath.lexically_normal().string();
        if (const auto it = meshCache_.find(key); it != meshCache_.end())
            return it->second.get(); // 失败时为 nullptr

        const auto result = resources_.loadMesh(resolvedPath);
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

    void Renderer::createGridMesh()
    {
        uploadMesh(primitives::grid(), gridMesh_);
    }

    void Renderer::createAxesMesh()
    {
        uploadMesh(primitives::axes(), axesMesh_);
    }

    const Renderer::TextureBuffers *Renderer::createTexture(const std::filesystem::path &resolvedPath)
    {
        const std::string key = resolvedPath.lexically_normal().string();
        if (const auto it = textureCache_.find(key); it != textureCache_.end())
            return it->second.get(); // 失败时为 nullptr

        const auto result = resources_.loadImage(resolvedPath);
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
        glUseProgram(program_);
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
        const glm::vec3 eye = scene::orbitEye(state.camera);
        const glm::mat4 view = scene::viewMatrix(state.camera);
        const glm::mat4 projection = scene::projectionMatrix(aspect);

        if (state.showGrid)
            drawGrid(view, projection, eye, state.groundZ);
        if (state.showAxes)
            drawAxes(view, projection);

        glUseProgram(program_);
        glUniformMatrix4fv(uView_, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProjection_, 1, GL_FALSE, glm::value_ptr(projection));
        setLightingUniforms(state, eye);

        if (state.showVisual)
            drawRobot(model, world_transforms);

        glBindVertexArray(0);
        glUseProgram(0);
    }

    std::vector<std::uint8_t> Renderer::captureBackbuffer(int width, int height) const
    {
        if (width <= 0 || height <= 0)
            return {};

        // 默认帧缓冲是双缓冲：draw() 之后、swapBuffers() 之前，后缓冲里正是本帧画面。
        glReadBuffer(GL_BACK);
        // 行紧密排列，避免默认 4 字节对齐在特殊宽度下插入 padding。
        glPixelStorei(GL_PACK_ALIGNMENT, 1);

        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) *
                                         static_cast<std::size_t>(height) * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

        glPixelStorei(GL_PACK_ALIGNMENT, 4); //恢复默认设置
        
        if (const GLenum error = glGetError(); error != GL_NO_ERROR)
        {
            spdlog::warn("captureBackbuffer 读取像素失败: GL error 0x{:x}", error);
            return {};
        }
        return pixels;
    }

    // 世界空间 Blinn-Phong：由方位角/仰角换算光的传播方向（指向被照物体）。
    void Renderer::setLightingUniforms(const scene::SceneState &state, const glm::vec3 &eye)
    {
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
    }

    void Renderer::drawRobot(
        const core::RobotModel &model,
        const std::unordered_map<std::string, glm::dmat4> &world_transforms)
    {
        for (const auto &[link_name, link] : model.links)
        {
            const auto it = world_transforms.find(link_name);
            if (it == world_transforms.end())
                continue;

            for (const core::Visual &visual : link.visuals)
                drawVisual(visual, it->second);
        }
    }

    void Renderer::drawVisual(const core::Visual &visual, const glm::dmat4 &T_world_link)
    {
        // T_world(link) · T_link->geometry
        const glm::dmat4 T_geom = T_world_link * core::kinematics::originToT(visual.origin);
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
            scale = glm::vec3(box.size);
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
            const auto &cylinder = std::get<core::CylinderGeometry>(visual.geometry.shape);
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
                return;
            scale = glm::vec3(mesh_geom.scale);
            break;
        }
        }

        model_mat = glm::scale(model_mat, scale);
        glUniformMatrix4fv(uModel_, 1, GL_FALSE, glm::value_ptr(model_mat));
        // 非等比缩放（如圆柱半径≠长度）必须用法线矩阵，直接用 mat3(model) 会把法线拉歪。
        const glm::mat3 normal_mat = glm::mat3(glm::transpose(glm::inverse(model_mat)));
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
