# 无界面入口：只依赖 core/log，CI 与无 GPU 环境可直接运行。
add_executable(urdfc main.cpp cli.h cli.cpp)
target_link_libraries(urdfc PRIVATE urdf_core urdf_log)

urdf_add_build_info(urdfc)
