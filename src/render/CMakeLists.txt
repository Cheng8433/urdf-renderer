include(FetchContent)

# GLFW 3.4：窗口、OpenGL 上下文与输入。
# 用 codeload 直链：CMake 内置 curl 跟随 github.com/archive 的 302 时可能超时。
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
  URL https://codeload.github.com/glfw/glfw/zip/refs/tags/3.4
  URL_HASH SHA256=a133ddc3d3c66143eba9035621db8e0bcf34dba1ee9514a9e23e96afd39fd57a
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(glfw)

# GLAD：3.3 core 加载器，生成文件已入库，构建不依赖 Python / 网络。
add_library(glad STATIC ${CMAKE_SOURCE_DIR}/third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC ${CMAKE_SOURCE_DIR}/third_party/glad/include)

add_library(urdf_render STATIC
  window.h window.cpp
  render.h ShaderSources.h PrimitiveMeshes.h PrimitiveMeshes.cpp render.cpp)

target_include_directories(urdf_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# GLFW / GLAD / OpenGL 只在 render 内部使用，按私有依赖链接。
# urdf_io 负责 mesh 文件加载（render 只消费 CPU 数据并上传 GPU），urdf_log 提供 spdlog。
# OpenGL::GL 是目录作用域的导入目标，find_package 放在顶层 CMakeLists。
target_link_libraries(urdf_render PRIVATE glfw glad OpenGL::GL urdf_scene urdf_core urdf_io urdf_log)
