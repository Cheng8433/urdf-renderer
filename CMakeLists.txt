cmake_minimum_required(VERSION 3.25)
# C 语言供第三方 GLAD 的 gl.c 使用。
project(urdf-renderer VERSION 0.1.0 LANGUAGES C CXX)

# 依赖的下载/解压与编译产物默认放各自 build 目录的 _deps/：
# 不同编译器（MSVC/MinGW）与配置（Debug/Release）的 .obj/.lib 互不兼容，不能共用构建树。
set(FETCHCONTENT_BASE_DIR "${CMAKE_BINARY_DIR}/_deps" CACHE PATH "FetchContent 下载/构建根目录" FORCE)

# 若仓库根的 .deps/ 里已有旧版下载并解压的源码，直接复用，避免重复下载；
# 只复用源码，编译产物仍由各 build 目录独立生成。
set(_urdf_shared_deps "${CMAKE_SOURCE_DIR}/.deps")
foreach(_urdf_dep tinyxml2 glm spdlog assimp glfw imgui nativefiledialog_extended googletest)
  if(EXISTS "${_urdf_shared_deps}/${_urdf_dep}-src")
    string(TOUPPER "${_urdf_dep}" _urdf_dep_upper)
    set(FETCHCONTENT_SOURCE_DIR_${_urdf_dep_upper} "${_urdf_shared_deps}/${_urdf_dep}-src")
    unset(_urdf_dep_upper)
  endif()
endforeach()
unset(_urdf_shared_deps)
unset(_urdf_dep)

if(MSVC)
  # /utf-8 等价于 /source-charset:utf-8 + /execution-charset:utf-8。
  # 写进 CMAKE_*_FLAGS 而不是 add_compile_options，是为了让 Assimp 等依赖的
  # CMake 检查（只看 CMAKE_CXX_FLAGS）能看到它，避免再加一遍 /source-charset 触发 D8016。
  if(NOT CMAKE_CXX_FLAGS MATCHES "/utf-8")
    string(APPEND CMAKE_CXX_FLAGS " /utf-8")
  endif()
  if(NOT CMAKE_C_FLAGS MATCHES "/utf-8")
    string(APPEND CMAKE_C_FLAGS " /utf-8")
  endif()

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

# 为可执行文件注入版本与构建日期；版本号唯一来源是上面的 project(VERSION)。
function(urdf_add_build_info target)
  string(TIMESTAMP URDF_RENDERER_BUILD_DATE "%Y-%m-%d")
  target_compile_definitions(${target} PRIVATE
    URDF_RENDERER_VERSION="${PROJECT_VERSION}"
    URDF_RENDERER_BUILD_DATE="${URDF_RENDERER_BUILD_DATE}")
endfunction()

# OpenGL::GL 是导入目标，作用域为当前目录及其子目录；
find_package(OpenGL REQUIRED)

add_subdirectory(third_party)
add_subdirectory(src)
add_subdirectory(test)
