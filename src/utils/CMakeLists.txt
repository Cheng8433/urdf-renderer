add_library(urdf_utils STATIC pathUtils.cpp pathUtils.h)

target_include_directories(urdf_utils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})