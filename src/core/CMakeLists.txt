add_library(urdf_core
            RobotModel.h
            RobotModel.cpp
             tools.h
            )

target_include_directories(urdf_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# urdf_log 传递 spdlog 的头文件路径与链接，core 内部也能直接用 spdlog
target_link_libraries(urdf_core PUBLIC glm::glm tinyxml2::tinyxml2 urdf_log)
