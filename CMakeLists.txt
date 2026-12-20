cmake_minimum_required(VERSION 3.16)
project(PlanetQuest LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# GLFW opens the window and reads the keyboard and mouse.
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND  OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS   OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw)

# GLAD loads the OpenGL functions (compatibility profile).
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

find_package(OpenGL REQUIRED)

add_executable(PlanetQuest
    src/main.cpp
    src/scene.cpp
    src/ui.cpp
    src/scene.h
    src/ui.h
    src/game_data.h)
target_include_directories(PlanetQuest PRIVATE third_party/stb third_party/nunito)
target_link_libraries(PlanetQuest PRIVATE glad glfw OpenGL::GL ${CMAKE_DL_LIBS})

if(MSVC)
    target_compile_definitions(PlanetQuest PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT PlanetQuest)
