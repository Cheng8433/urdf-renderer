add_library(glad STATIC ${CMAKE_SOURCE_DIR}/third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC ${CMAKE_SOURCE_DIR}/third_party/glad/include)

add_library(urdf_render STATIC
  window.h window.cpp
  render.h ShaderSources.h PrimitiveMeshes.h PrimitiveMeshes.cpp render.cpp)

target_include_directories(urdf_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(urdf_render PRIVATE glfw glad OpenGL::GL urdf_scene urdf_core urdf_io urdf_log)
