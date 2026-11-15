# 桌面入口：后续接入 GLFW/GLAD/ImGui 渲染管线。
add_executable(urdf-renderer main.cpp)
target_link_libraries(urdf-renderer PRIVATE urdf_core urdf_log)
