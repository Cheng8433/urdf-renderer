add_executable(urdfr main.cpp app.h app.cpp debug_model.h debug_model.cpp)

target_include_directories(urdfr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(urdfr PRIVATE urdf_core urdf_render urdf_ui urdf_log urdf_scene urdf_io)

urdf_add_build_info(urdfr)
