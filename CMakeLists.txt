cmake_minimum_required(VERSION 3.22)
project(stream-studio-obs VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 COMPONENTS Widgets Core Gui REQUIRED)

set(PLUGIN_SOURCES
    src/plugin-main.cpp
    src/audio-filter.cpp
    src/video-filter.cpp
)

set(PLUGIN_HEADERS
    src/plugin-helpers.hpp
    src/dsp-engine.hpp
    src/audio-presets.hpp
    src/video-presets.hpp
)

add_library(${PROJECT_NAME} MODULE ${PLUGIN_SOURCES} ${PLUGIN_HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE "${OBS_INCLUDE_DIR}")
target_link_directories(${PROJECT_NAME} PRIVATE "${OBS_LIB_DIR}")

target_link_libraries(${PROJECT_NAME} PRIVATE
    obs
    obs-frontend-api
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
)

if(WIN32)
    target_compile_definitions(${PROJECT_NAME} PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "stream-studio-obs"
    )
endif()
