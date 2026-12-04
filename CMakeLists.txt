# CMake build for the OpenGL demo.
#
# Dependencies are vendored under deps/ and built as part of this project:
#   * SDL3        (deps/SDL3)      -> SDL3::SDL3
#   * GLAD        (deps/glad)      -> glad (static, generated for GL 4.6)
#   * GLM         (deps/glm)       -> glm (header-only)
#   * Dear ImGui  (deps/imgui)     -> imgui
#
# Build:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build -j
#   ./build/demo

cmake_minimum_required(VERSION 3.24)

project(demo VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# --- Dependencies ------------------------------------------------------------

# SDL3: built from source with the X11 and Wayland video drivers enabled
# (auto-detected from the installed system libraries).
# XTEST is only used for synthetic input testing, so disable it to avoid a
# hard dependency on libXtst-devel.
set(SDL3_DIR ${CMAKE_SOURCE_DIR}/deps/SDL3)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
set(SDL3_BUILD_LFS OFF CACHE BOOL "" FORCE) # not needed for this project
add_subdirectory(${SDL3_DIR} ${CMAKE_BINARY_DIR}/deps/SDL3 EXCLUDE_FROM_ALL)

# GLAD: generated loader for the OpenGL 4.6 core profile.
add_library(glad STATIC ${CMAKE_SOURCE_DIR}/deps/glad/src/gl.c)
target_include_directories(glad PUBLIC ${CMAKE_SOURCE_DIR}/deps/glad/include)

# GLM: header-only.
add_library(glm INTERFACE)
target_include_directories(glm INTERFACE ${CMAKE_SOURCE_DIR}/deps/glm)

# Dear ImGui: core plus the SDL3 and OpenGL3 backends.
set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/deps/imgui)
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3 glad glm)
# The ImGui backends use the GLAD loader (provided by our glad target)
# instead of their bundled imgl3w. With IMGUI_IMPL_OPENGL_LOADER_CUSTOM the
# backend assumes the application's GL header (glad/gl.h) is already
# included; the precompiled header provides its types to every imgui TU.
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_CUSTOM)
target_precompile_headers(imgui PRIVATE ${CMAKE_SOURCE_DIR}/deps/glad/include/glad/gl.h)

# --- The demo ----------------------------------------------------------------

find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

add_executable(demo
    src/main.cc
    src/engine.cc
    src/camera.cc
    src/polygon.cc
    src/imgui_handler.cc
    src/shader_program.cc)

target_link_libraries(demo PRIVATE
    SDL3::SDL3
    glad
    glm
    imgui
    OpenGL::GL
    Threads::Threads)

target_compile_options(demo PRIVATE -Wall -Wextra)

# Copy the built SDL3 shared library next to the executable so it can run
# without being installed.
if(NOT WIN32)
    add_custom_command(TARGET demo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3>
            ${CMAKE_BINARY_DIR}/
        COMMENT "Copying SDL3 library next to demo")
endif()
