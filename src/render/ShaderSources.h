#pragma once

// 渲染器全部 GLSL 源码集中在这里，render.cpp 只负责编译、链接与 uniform 绑定。
// 用内联常量而不是运行时读文件：免去部署时复制 .glsl 的麻烦，也便于调试时直接看排版。
namespace urdf_renderer::render::shaders
{
    // 实体几何：世界空间 Blinn-Phong，有纹理时用纹理替代材质颜色。
    inline constexpr char kEntityVertexShader[] = R"(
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

    inline constexpr char kEntityFragmentShader[] = R"(
        #version 330 core
        in vec3 v_world_pos;
        in vec3 v_normal;
        in vec2 v_uv;                     // 无纹理时为 (0,0)，u_has_texture 关闭采样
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
    inline constexpr char kGridVertexShader[] = R"(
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

    inline constexpr char kGridFragmentShader[] = R"(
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
    inline constexpr char kAxesVertexShader[] = R"(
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

    inline constexpr char kAxesFragmentShader[] = R"(
        #version 330 core
        uniform vec4 u_color;
        out vec4 frag_color;

        void main()
        {
            frag_color = u_color;
        }
        )";
}
