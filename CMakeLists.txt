# CMake build for the OpenGL demo.
#
# Dependencies come from pinned release tarballs (see cmake/deps.cmake) and
# are fetched at configure time by FetchContent:
#   * SDL3        -> SDL3::SDL3  (built statically into the demo, so the
#                                 executable is a single portable file)
#   * GLAD        -> glad        (static, generated for GL 4.6, kept in-repo
#                                 under deps/glad - it is generated code, not
#                                 a versioned dependency)
#   * GLM         -> glm         (header-only)
#   * Dear ImGui  -> imgui       (core plus the SDL3 and OpenGL3 backends;
#                                 Dear ImGui does not ship a CMakeLists.txt,
#                                 so its sources are compiled here)
#
# The first configure of a build directory needs internet access to download
# the pinned tarballs; afterwards the sources are cached in the build
# directory and reconfigures/builds work offline.
#
# Update dependencies with scripts/update_deps.py (it pins the latest
# upstream releases in cmake/deps.cmake).
#
# Build:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build -j
#   ./build/demo

cmake_minimum_required(VERSION 3.25)

# 3.24 was the original floor; 3.25 is required because the glibc probe
# below uses try_run()'s SOURCES keyword signature (added in 3.25; older
# CMake fails the configure with "Unknown arguments"). GitHub's runners
# ship a much newer CMake, so CI never caught the mismatch.

project(demo VERSION 0.5.1 LANGUAGES C CXX)

# The demo is C++20; the C standard only matters for the GLAD loader.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Default to a Release build when the user did not pick one explicitly
# (single-config generators; multi-config ones like Xcode are left alone).
# No FORCE: a plain cache set only writes the value when the cache entry is
# absent, which is exactly the "default if unset" semantics wanted here.
# FORCE would rewrite the cache entry on every configure and could clobber a
# build type the user set (e.g. by reconfiguring an existing build dir with a
# different -DCMAKE_BUILD_TYPE).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
endif()

include(FetchContent)
include(CheckCXXSourceCompiles)

# Probe for glibc, to bake the version this binary requires into the
# --version output (a binary runs only on glibc >= its build host, so
# building the portable one on the oldest target machine matters). On glibc
# systems, compile a tiny program against <gnu/libc-version.h> (the header
# exists exactly when glibc does); if it compiles, link it and capture the
# version string. On anything else (musl, macOS, Windows) the probe fails
# and no define is set. If the probe compiles but cannot be run
# (cross-compiling, a noexec build directory), the version stays empty —
# main.cc skips the "Requires: glibc" line then, so a missing define is
# never a build error.
set(_glibc_probe_source
    "#include <gnu/libc-version.h>
     #include <stdio.h>
     int main(void) { printf(\"%s\", gnu_get_libc_version()); return 0; }")
set(_glibc_version "")
check_cxx_source_compiles("${_glibc_probe_source}" GLIBC_HEADER_FOUND)
if(GLIBC_HEADER_FOUND)
    # try_run() takes a real source file (it infers the language from the
    # extension), so write the probe into the build tree and run it.
    set(_glibc_probe_src "${CMAKE_BINARY_DIR}/CMakeFiles/glibc-probe-src.cc")
    file(WRITE "${_glibc_probe_src}" "${_glibc_probe_source}")
    # try_run() must report both a compile result and an exit code; only the
    # captured output is used, so the two result variables are intentionally
    # discarded (an empty RUN_OUTPUT_VARIABLE already means "no version").
    try_run(_glibc_probe_result _glibc_probe_exit
            SOURCES "${_glibc_probe_src}"
            RUN_OUTPUT_VARIABLE _glibc_version)
    if(_glibc_version STREQUAL "")
        # The probe program compiled but its output did not come through
        # (e.g. cross-compiling, where the binary cannot be run): do not
        # guess — just omit the line.
        message(STATUS "glibc probe compiled but produced no output; "
                       "the 'Requires: glibc' line will be omitted")
    endif()
endif()
if(NOT _glibc_version STREQUAL "")
    message(STATUS "glibc detected at configure time: ${_glibc_version}")
endif()

# GLM and Dear ImGui are fetched as plain sources (their CMake projects are
# not used), so FetchContent_Populate is called directly. On CMake >= 3.30
# that is deprecated unless CMP0169 is OLD.
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

# --- Dependencies ------------------------------------------------------------

# Pinned tarballs. The hashes make re-downloads verifiable: if a pinned URL
# ever served different bytes (or a tag was re-pointed), configure fails
# instead of silently building something else. See cmake/deps.cmake for the
# pins themselves.
include(cmake/deps.cmake)

# SDL3: built from source with the X11 and Wayland video drivers enabled
# (auto-detected from the installed system libraries).
# XTEST is only used for synthetic input testing, so disable it to avoid a
# hard dependency on libXtst-devel.
#
# SDL3 itself is linked STATICALLY: the shared build makes the executable
# depend on libSDL3.so.0 (found only through an absolute RUNPATH into the
# build tree), so a plain `cp demo other-machine` would not run. Static
# linking makes demo a single portable file. (SDL's *optional* system
# libraries, like libX11, remain dynamic and are loaded at run time.)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
set(SDL3_BUILD_LFS OFF CACHE BOOL "" FORCE) # not needed for this project
FetchContent_MakeAvailable(sdl3)

# GLAD: generated loader for the OpenGL 4.6 core profile. Kept in the
# repository because it is generated code (glad2, no versioned releases):
# regenerate with
#   glad --api "gl:core=4.6" --out-path deps/glad --quiet --reproducible c
add_library(glad STATIC deps/glad/src/gl.c)
target_include_directories(glad PUBLIC deps/glad/include)

# GLM: header-only. Its own CMakeLists is incompatible with newer CMake
# versions, so instead of using it we fetch the sources (without configuring
# them) and expose the headers through a plain INTERFACE target.
FetchContent_Populate(glm)
add_library(glm INTERFACE)
target_include_directories(glm INTERFACE ${glm_SOURCE_DIR})

# Dear ImGui: core plus the SDL3 and OpenGL3 backends. Dear ImGui does not
# ship a CMakeLists.txt, so we fetch the sources (without configuring them)
# and compile them directly.
FetchContent_Populate(imgui)
# imgui_demo.cpp is included on purpose even though the demo never opens
# ImGui's own demo windows: it is readable reference code for anyone
# learning Dear ImGui, and it costs a few KB in the static library. Drop
# the line if binary size ever matters more than that.
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3 glad glm)
# The ImGui backends use the GLAD loader (provided by our glad target)
# instead of their bundled imgl3w. IMGUI_IMPL_OPENGL_LOADER_CUSTOM makes the
# backend assume the application's GL header (glad/gl.h) is already
# included; the precompiled header provides its types to every imgui TU.
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_CUSTOM)
target_precompile_headers(imgui PRIVATE ${CMAKE_SOURCE_DIR}/deps/glad/include/glad/gl.h)

# --- The demo ----------------------------------------------------------------

# The system OpenGL (for linking) and pthreads (for std::thread, which the
# software frame limiter uses).
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

# The executable. Every source file is listed explicitly (no GLOB): the
# project is small enough that an explicit list is clearer, and GLOB would
# hide files added by accident.
add_executable(demo
    src/main.cc
    src/engine.cc
    src/platform.cc
    src/renderer.cc
    src/audio.cc
    src/camera.cc
    src/entity.cc
    src/input.cc
    src/game.cc
    src/physics.cc
    src/polygon.cc
    src/imgui_handler.cc
    src/shader_program.cc
    src/shaders.cc
    src/texture.cc)

target_link_libraries(demo PRIVATE
    SDL3::SDL3
    glad
    glm
    imgui
    OpenGL::GL
    Threads::Threads)

# The build type for the --version output ("unspecified" for multi-config
# generators like Visual Studio or Xcode, where the build type is chosen at
# build time). The glibc version (probed above, empty on non-glibc systems)
# is baked in here too.
#
# DEMO_VERSION_STRING is baked from project() VERSION so the version has
# exactly one source of truth; includes.hh reads this macro instead of
# hardcoding the string (its fallback keeps the file compilable outside the
# CMake build — keep it in sync when bumping manually).
if(CMAKE_BUILD_TYPE)
    set(_demo_build_type "${CMAKE_BUILD_TYPE}")
else()
    set(_demo_build_type "unspecified")
endif()
target_compile_definitions(demo PRIVATE
    DEMO_VERSION_STRING="OpenGL Demo v${PROJECT_VERSION}")
target_compile_definitions(demo PRIVATE DEMO_BUILD_TYPE="${_demo_build_type}")
# Defined unconditionally: an empty value means "glibc version unknown"
# (non-glibc system, or the probe could not run), and main.cc's --version
# output skips the "Requires: glibc" line then.
target_compile_definitions(demo PRIVATE DEMO_GLIBC_VERSION="${_glibc_version}")

# The shaders/ directory in the source tree, baked in so the binary can find
# its shader files when run straight from the build tree (the primary
# resolution path is the directory next to the executable — see
# src/shaders.cc).
target_compile_definitions(demo PRIVATE
    DEMO_SHADERS_DIR="${CMAKE_SOURCE_DIR}/shaders")

# The assets/sounds/ directory in the source tree, same pattern as the
# shaders (see src/audio.cc): the binary finds its WAV files next to the
# executable first, then here.
target_compile_definitions(demo PRIVATE
    DEMO_SOUNDS_DIR="${CMAKE_SOURCE_DIR}/assets/sounds")

# Copy the shader files next to the binary, so build/demo finds them (and a
# future `cp demo other-machine` carries its shaders along). POST_BUILD keeps
# this out of the compile steps; the shaders change rarely, so the copy is
# cheap enough to run every build. The destination is $<TARGET_FILE_DIR:demo>
# rather than the build directory: multi-config generators (Visual Studio,
# Xcode) put the binary in a per-config subdirectory such as build/Release/.
add_custom_command(TARGET demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:demo>/shaders"
    COMMENT "Copying shaders/ next to the binary")

# Same for the sound files (assets/sounds/ -> <exe-dir>/assets/sounds/), so
# the binary run from the build tree finds them through candidate 1 as well.
add_custom_command(TARGET demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:demo>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/sounds"
            "$<TARGET_FILE_DIR:demo>/assets/sounds"
    COMMENT "Copying assets/sounds/ next to the binary")

# Warnings for the demo. -Wall -Wextra are GCC/Clang flags; MSVC has its own
# (/W4 etc.) and would treat the unknown flags as errors under /WX, so they
# are only added for compilers that understand them.
if(MSVC)
    target_compile_options(demo PRIVATE /W4)
else()
    target_compile_options(demo PRIVATE -Wall -Wextra)
endif()
