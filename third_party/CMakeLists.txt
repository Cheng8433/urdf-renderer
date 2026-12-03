# stb_image 官方就推荐直接拷贝单头文件使用（无版本 tag、无构建目标）。

add_library(stb_image INTERFACE)
add_library(stb::stb_image ALIAS stb_image)
target_include_directories(stb_image INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/stb)
