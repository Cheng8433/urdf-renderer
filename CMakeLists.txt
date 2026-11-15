cmake_minimum_required(VERSION 3.25)
# C 语言供第三方 GLAD 的 gl.c 使用。
project(urdf-renderer VERSION 0.1.0 LANGUAGES C CXX)

# 依赖源码统一放仓库根的 .deps/（被 .gitignore 忽略，msvc/mingw 预设共用，不用每个 build 目录重下一份）
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/.deps" CACHE PATH "FetchContent download root")

if(MSVC)
  add_compile_options(/utf-8)

  if(NOT DEFINED ENV{INCLUDE})
    message(WARNING
      "检测到 MSVC 编译器，但当前进程没有 INCLUDE/LIB 环境变量。\n"
      "请先运行 scripts/setup-msvc.ps1 生成 CMakeUserPresets.json，"
      "然后使用 msvc-debug / msvc-release 预设；否则会在缺少标准头文件（C1034）时失败。")
  endif()
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

# OpenGL::GL 是导入目标，作用域为当前目录及其子目录；
find_package(OpenGL REQUIRED)

add_subdirectory(src)
add_subdirectory(test)
