# 第三方依赖统一在本目录声明。third_party 在 src/render、src/ui 之前配置，
# 因此 glfw 目标对两者都可见，不依赖 src/CMakeLists 中 render → ui 的顺序。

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

# stb_image 官方就推荐直接拷贝单头文件使用（无版本 tag、无构建目标）。

add_library(stb_image INTERFACE)
add_library(stb::stb_image ALIAS stb_image)
target_include_directories(stb_image INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/stb)
