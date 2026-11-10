add_library(urdf_core
            diagnostic/Diagnostic.h
            model/RobotModel.h
            model/RobotModel.cpp
            parser/UrdfParser.h
            parser/UrdfParser.cpp
            parser/ParseContext.h
            parser/XmlUtil.h
            parser/XmlUtil.cpp
            parser/ElementParsers.h
            parser/ElementParsers.cpp
            validate/Validate.h
            validate/Validate.cpp
            kinematics/Transform.h
            )

target_include_directories(urdf_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# glm 出现在公共头文件里；tinyxml2 只在解析器内部使用。
# core 不打印日志，诊断以 Diagnostic 数据返回，因此不依赖 urdf_log/spdlog。
target_link_libraries(urdf_core PUBLIC glm::glm PRIVATE tinyxml2::tinyxml2)
