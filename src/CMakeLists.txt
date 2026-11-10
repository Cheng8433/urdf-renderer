include(FetchContent)
add_executable(urdf-renderer main.cpp)

find_package(tinyxml2 CONFIG QUIET)

if(NOT tinyxml2_FOUND)
  message(STATUS "tinyxml2: 系统包未找到，FetchContent 下载 11.0.0")
  FetchContent_Declare(tinyxml2
    URL https://github.com/leethomason/tinyxml2/archive/refs/tags/11.0.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  set(tinyxml2_BUILD_TESTING OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(tinyxml2)
endif()

find_package(glm CONFIG QUIET)

if(NOT glm_FOUND)
  message(STATUS "glm: 系统包未找到，FetchContent 下载 1.0.3")
  FetchContent_Declare(glm
    URL https://github.com/g-truc/glm/archive/refs/tags/1.0.3.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(glm)
endif()

find_package(spdlog CONFIG QUIET)
if(NOT spdlog_FOUND)
  message(STATUS "spdlog: 系统包未找到，FetchContent 下载 1.17.0")
  set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
  set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(SPDLOG_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(spdlog
    URL https://github.com/gabime/spdlog/archive/refs/tags/v1.17.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(spdlog)
endif()

if(NOT TARGET spdlog::spdlog)
  message(FATAL_ERROR "spdlog::spdlog 目标不存在：系统包与 FetchContent 都失败了")
endif()

if(TARGET glm::glm)
  target_link_libraries(urdf-renderer PRIVATE glm::glm)
else()
  message(FATAL_ERROR "glm::glm 目标不存在：系统包与 FetchContent 都失败了")
endif()

if(TARGET tinyxml2::tinyxml2)
  target_link_libraries(urdf-renderer PRIVATE tinyxml2::tinyxml2)
else()
  message(FATAL_ERROR "tinyxml2::tinyxml2 目标不存在：系统包与 FetchContent 都失败了")
endif()

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT urdf-renderer)

target_include_directories(urdf-renderer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(core)
add_subdirectory(log)

target_link_libraries(urdf-renderer PRIVATE urdf_core urdf_log)
