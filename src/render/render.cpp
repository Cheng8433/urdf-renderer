#include "render.h"
#include "kinematics/Transform.h"
// GLAD 必须先于 GLFW，并禁用 GLFW 自带 GL 头，避免与加载器冲突。
#define GLFW_INCLUDE_NONE
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <string>

namespace urdf_renderer::render
{
    namespace
    {
        // 深色背景，后续可挪到 SceneState 的显示设置里。
        constexpr float kClearColor[4] = {0.09f, 0.10f, 0.12f, 1.0f};

        // 着色器源码
        const char *kVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 a_position;
            layout(location = 1) in vec3 a_normal;

            uniform mat4 u_model;
            uniform mat4 u_view;
            uniform mat4 u_projection;

            out vec3 v_normal;

            void main()
            {
                v_normal = mat3(u_model) * a_normal;   // 现在不用光照，先留给下一步
                 gl_Position = u_projection * u_view * u_model * vec4(a_position, 1.0);
            }
            )";

        const char *kFragmentShader = R"(
            #version 330 core
            in vec3 v_normal;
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

        // 测试例子
        const float kCubeVertices[] = {
            // -Z 面
            -0.5f,
            -0.5f,
            -0.5f,
            0.0f,
            0.0f,
            -1.0f,
            0.5f,
            -0.5f,
            -0.5f,
            0.0f,
            0.0f,
            -1.0f,
            0.5f,
            0.5f,
            -0.5f,
            0.0f,
            0.0f,
            -1.0f,
            0.5f,
            0.5f,
            -0.5f,
            0.0f,
            0.0f,
            -1.0f,
            -0.5f,
            0.5f,
            -0.5f,
            0.0f,
            0.0f,
            -1.0f,
            -0.5f,
            -0.5f,
            -0.5f,
            0.0f,
            0.0f,
            -1.0f,
            // +Z 面
            -0.5f,
            -0.5f,
            0.5f,
            0.0f,
            0.0f,
            1.0f,
            0.5f,
            -0.5f,
            0.5f,
            0.0f,
            0.0f,
            1.0f,
            0.5f,
            0.5f,
            0.5f,
            0.0f,
            0.0f,
            1.0f,
            0.5f,
            0.5f,
            0.5f,
            0.0f,
            0.0f,
            1.0f,
            -0.5f,
            0.5f,
            0.5f,
            0.0f,
            0.0f,
            1.0f,
            -0.5f,
            -0.5f,
            0.5f,
            0.0f,
            0.0f,
            1.0f,
            // -X 面
            -0.5f,
            0.5f,
            0.5f,
            -1.0f,
            0.0f,
            0.0f,
            -0.5f,
            0.5f,
            -0.5f,
            -1.0f,
            0.0f,
            0.0f,
            -0.5f,
            -0.5f,
            -0.5f,
            -1.0f,
            0.0f,
            0.0f,
            -0.5f,
            -0.5f,
            -0.5f,
            -1.0f,
            0.0f,
            0.0f,
            -0.5f,
            -0.5f,
            0.5f,
            -1.0f,
            0.0f,
            0.0f,
            -0.5f,
            0.5f,
            0.5f,
            -1.0f,
            0.0f,
            0.0f,
            // +X 面
            0.5f,
            0.5f,
            0.5f,
            1.0f,
            0.0f,
            0.0f,
            0.5f,
            0.5f,
            -0.5f,
            1.0f,
            0.0f,
            0.0f,
            0.5f,
            -0.5f,
            -0.5f,
            1.0f,
            0.0f,
            0.0f,
            0.5f,
            -0.5f,
            -0.5f,
            1.0f,
            0.0f,
            0.0f,
            0.5f,
            -0.5f,
            0.5f,
            1.0f,
            0.0f,
            0.0f,
            0.5f,
            0.5f,
            0.5f,
            1.0f,
            0.0f,
            0.0f,
            // -Y 面
            -0.5f,
            -0.5f,
            -0.5f,
            0.0f,
            -1.0f,
            0.0f,
            0.5f,
            -0.5f,
            -0.5f,
            0.0f,
            -1.0f,
            0.0f,
            0.5f,
            -0.5f,
            0.5f,
            0.0f,
            -1.0f,
            0.0f,
            0.5f,
            -0.5f,
            0.5f,
            0.0f,
            -1.0f,
            0.0f,
            -0.5f,
            -0.5f,
            0.5f,
            0.0f,
            -1.0f,
            0.0f,
            -0.5f,
            -0.5f,
            -0.5f,
            0.0f,
            -1.0f,
            0.0f,
            // +Y 面
            -0.5f,
            0.5f,
            -0.5f,
            0.0f,
            1.0f,
            0.0f,
            0.5f,
            0.5f,
            -0.5f,
            0.0f,
            1.0f,
            0.0f,
            0.5f,
            0.5f,
            0.5f,
            0.0f,
            1.0f,
            0.0f,
            0.5f,
            0.5f,
            0.5f,
            0.0f,
            1.0f,
            0.0f,
            -0.5f,
            0.5f,
            0.5f,
            0.0f,
            1.0f,
            0.0f,
            -0.5f,
            0.5f,
            -0.5f,
            0.0f,
            1.0f,
            0.0f,
        };
    }

    Renderer::Renderer()
    {
        // 上下文由 Window 先创建，App 的成员顺序保证了这里可以安全调用 GL。
        glClearColor(kClearColor[0], kClearColor[1], kClearColor[2], kClearColor[3]);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);

        // URDF 的几何体（box/sphere/cylinder/mesh）按逆时针为正面。
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        createShaderProgram();
        createBoxMesh();
    }

    Renderer::~Renderer()
    {
        if (vbo_)
            glDeleteBuffers(1, &vbo_);
        if (vao_)
            glDeleteVertexArrays(1, &vao_);
        if (program_)
            glDeleteProgram(program_);
    }

    void Renderer::createShaderProgram()
    {
        program_ = linkProgram(kVertexShader, kFragmentShader);
        uModel_ = glGetUniformLocation(program_, "u_model");
        uView_ = glGetUniformLocation(program_, "u_view");
        uProjection_ = glGetUniformLocation(program_, "u_projection");
        uColor_ = glGetUniformLocation(program_, "u_color");
    }

    void Renderer::createBoxMesh()
    {
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(kCubeVertices), kCubeVertices, GL_STATIC_DRAW);

        // 每个顶点 6 个 float：position(3) + normal(3)
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                              reinterpret_cast<void *>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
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

        glUseProgram(program_);

        // URDF 是 Z-up；相机先固定，后面再做成可交互
        const glm::mat4 view = glm::lookAt(
            glm::vec3(2.0f, -3.0f, 2.0f), // eye
            glm::vec3(0.0f, 0.0f, 0.5f),  // target
            glm::vec3(0.0f, 0.0f, 1.0f)); // up
        const glm::mat4 projection = glm::perspective(
            glm::radians(45.0f), aspect, 0.01f, 100.0f);

        glUniformMatrix4fv(uView_, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProjection_, 1, GL_FALSE, glm::value_ptr(projection));

        glBindVertexArray(vao_);

        if (state.showVisual)
        {
            for (const auto &[link_name, link] : model.links)
            {
                const auto it = world_transforms.find(link_name);
                if (it == world_transforms.end())
                    continue;

                for (const core::Visual &visual : link.visuals)
                {
                    if (core::getGeometryType(visual.geometry) != core::Geomtype::Box)
                        continue; // sphere/cylinder/mesh 后续再补

                    const auto &box = std::get<core::BoxGeometry>(visual.geometry.shape);

                    // T_world(link) · T_link->geometry
                    const glm::dmat4 T_geom =
                        it->second * core::kinematics::originToT(visual.origin);
                    glm::mat4 model_mat(T_geom);                            // double → float
                    model_mat = glm::scale(model_mat, glm::vec3(box.size)); // 单位立方体按 size 缩放

                    glUniformMatrix4fv(uModel_, 1, GL_FALSE, glm::value_ptr(model_mat));
                    const glm::vec4 color(visual.material.color.rgba);
                    glUniform4fv(uColor_, 1, glm::value_ptr(color));

                    glDrawArrays(GL_TRIANGLES, 0, 36);
                }
            }
        }

        glBindVertexArray(0);
        glUseProgram(0);
    }
}
