include(FetchContent)

# Dear ImGui v1.93.0-docking：官方仓库不带 CMakeLists，这里手工建静态库，
# 并把 GLFW / OpenGL3 后端一起编进去。codeload 直链避免 archive 跳转超时。
FetchContent_Declare(imgui
  URL https://codeload.github.com/ocornut/imgui/zip/refs/tags/v1.93.0-docking
  URL_HASH SHA256=302ccb19cf6ff803ebc970b4f96d59c95dd3a32169453ad5c503cab67c057992
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(imgui)

# nativefiledialog-extended v1.4.1：跨平台原生文件对话框封装，提供 CMake 目标 nfd。
FetchContent_Declare(nativefiledialog_extended
  URL https://codeload.github.com/btzy/nativefiledialog-extended/tar.gz/refs/tags/v1.4.1
  URL_HASH SHA256=4a01eafa921169f009f3e83bea8e287d9e5d0b94ca9064cf7f0a546652d7c884
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(NFD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NFD_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nativefiledialog_extended)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)

target_include_directories(imgui PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends)

# 后端要在 GLFW 窗口的上下文里提交绘制命令；
# glfw 目标由 src/render 定义（src/CMakeLists 先配置 render 再配置 ui）。
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

# 界面层：UiLayer 等实现放在 ui_layer.cpp，ImGui 及后端通过 imgui 目标传递。
# urdf_core 用于读取 RobotModel；头文件里只做前置声明。
add_library(urdf_ui STATIC ui_layer.cpp ui_layer.h)
target_include_directories(urdf_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(urdf_ui PUBLIC imgui PRIVATE urdf_core nfd urdf_scene urdf_utils)
