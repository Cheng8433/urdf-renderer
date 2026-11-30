add_library(urdf_io STATIC
  IoTypes.h
  MeshLoader.h MeshLoader.cpp
  ImageLoader.h ImageLoader.cpp
  ResourceLoader.h ResourceLoader.cpp)

target_include_directories(urdf_io PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# 只做 CPU 侧资源读取与解码，不依赖 GL / ImGui；glm 出现在公共头文件里。
target_link_libraries(urdf_io PUBLIC glm::glm)
