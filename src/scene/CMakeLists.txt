add_library(urdf_scene INTERFACE)
target_include_directories(urdf_scene INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
# 状态与相机辅助函数直接使用 glm 类型/函数，ground.h 还依赖领域模型，均对消费者可见。
target_link_libraries(urdf_scene INTERFACE glm::glm urdf_core)