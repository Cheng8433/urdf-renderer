include(FetchContent)

# Assimp：mesh 文件（STL/OBJ/DAE）的统一解析库。
# 只启用需要的 importer，关闭导出/工具/测试/样例，压缩构建体积与时间。
find_package(assimp CONFIG QUIET)

if(NOT assimp_FOUND)
  message(STATUS "assimp: 系统包未找到，FetchContent 下载 6.0.6（仅启用 STL/OBJ/DAE importer）")
  set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
  set(ASSIMP_BUILD_STL_IMPORTER ON CACHE BOOL "" FORCE)
  set(ASSIMP_BUILD_OBJ_IMPORTER ON CACHE BOOL "" FORCE)
  set(ASSIMP_BUILD_COLLADA_IMPORTER ON CACHE BOOL "" FORCE)
  set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
  set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
  set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
  set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)

  # codeload 直链：与 GLFW 相同，避免 github.com/archive 的 302 重定向超时。
  FetchContent_Declare(assimp
    URL https://codeload.github.com/assimp/assimp/zip/refs/tags/v6.0.6
    URL_HASH SHA256=951667a2d0f2068456a34ef017645d82e0f3d0eabc36440384fbe3054f665407
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(assimp)
endif()

if(NOT TARGET assimp::assimp)
  message(FATAL_ERROR "assimp::assimp 目标不存在：系统包与 FetchContent 都失败了")
endif()

add_library(urdf_io STATIC
  IoTypes.h
  MeshLoader.h MeshLoader.cpp
  ImageLoader.h ImageLoader.cpp
  ImageWriter.h ImageWriter.cpp
  ResourceManager.h ResourceManager.cpp)

target_include_directories(urdf_io PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(urdf_io PUBLIC glm::glm urdf_utils PRIVATE assimp::assimp stb::stb_image)
