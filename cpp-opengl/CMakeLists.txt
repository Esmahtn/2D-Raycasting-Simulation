cmake_minimum_required(VERSION 3.14)
project(RaycastingSimulation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------
# GLFW'yi otomatik indir ve derle (FetchContent)
# ---------------------------------------------------------------------
include(FetchContent)

set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
)
FetchContent_MakeAvailable(glfw)

# ---------------------------------------------------------------------
# OpenGL
# ---------------------------------------------------------------------
find_package(OpenGL REQUIRED)

# ---------------------------------------------------------------------
# Uygulama
# ---------------------------------------------------------------------
add_executable(raycasting src/main.cpp)

target_include_directories(raycasting PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(raycasting PRIVATE glfw OpenGL::GL)

if (MSVC)
    target_compile_options(raycasting PRIVATE /utf-8)
endif()
