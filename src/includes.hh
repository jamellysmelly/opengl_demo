/*
 * Copyright (C) 2022-2026 Jamal Royce Smith <smellyjamelly@shaw.ca>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

// The single include every translation unit pulls in first. It brings in the
// GL loader (GLAD), SDL3, Dear ImGui, and GLM (plus the standard library) in
// the order they must appear, and defines the project-wide constants: the
// demo version, the OpenGL context version we request, and the GLSL source
// version.

// Include the GL loader (GLAD) before any other GL header. glad/gl.h wraps
// its declarations in extern "C" only when included from C, so include it
// in C linkage from C++ (this is the pattern GLAD recommends for C++).
extern "C" {
#include <glad/gl.h>
}

#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp> // glm::value_ptr
#include <glm/mat4x4.hpp>       // glm::mat4
#include <glm/vec3.hpp>         // glm::vec3
#include <glm/vec4.hpp>         // glm::vec4

#include <cfloat> // FLT_MAX (FPS display guard in imgui_handler.cc)
#include <chrono> // std::chrono::steady_clock
#include <cstdint>
#include <cstdio>     // sscanf
#include <functional> // std::function (Platform's event listener)
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

// Demo version. A string_view, not a std::string: it is a literal that is
// only ever read (printed, passed to SDL), so the static-init heap
// allocation a std::string would pay is pure waste. (Callers that need a
// C string use .data(), which is null-terminated because the view is built
// from a literal.)
//
// Baked in by CMake (DEMO_VERSION_STRING, from project() VERSION) so the
// version has exactly one source of truth. The fallback keeps this file
// compilable outside the CMake build; keep it in sync when bumping manually.
#ifndef DEMO_VERSION_STRING
#define DEMO_VERSION_STRING "OpenGL Demo v0.5.0"
#endif
inline constexpr std::string_view demo_version = DEMO_VERSION_STRING;

// Disclaimer. Same reasoning as demo_version: read-only literal.
inline constexpr std::string_view disclaimer =
    "Copyright (C) 2022-2026 Jamal Royce Smith \n"
    "This program comes with ABSOLUTELY NO WARRANTY.\n"
    "This is free software, and you are welcome\n"
    "to redistribute it under certain conditions.\n\n"
    "My free and open source projects can be found at \n"
    "https://github.com/jamellysmelly including \n"
    "this one!\n";

// Requested core profile context version. 4.6 is requested, but any core
// profile 4.3 or newer is accepted (e.g. some older drivers only expose 4.3,
// and the demo only uses features from 4.3 and below).
inline constexpr int OPENGL_MAJOR_VERSION = 4;
inline constexpr int OPENGL_MINOR_VERSION = 6;
inline constexpr int OPENGL_MIN_MAJOR_VERSION = 4;
inline constexpr int OPENGL_MIN_MINOR_VERSION = 3;

// The GLSL version directive the shader files start with (the shaders/
// sources each open with "#version 430 core"; this constant exists for the
// ImGui OpenGL3 backend, which is told the same version at init). Kept in
// sync with the shader files by hand — there are four of them.
inline constexpr std::string_view glsl_version_directive = "#version 430 core\n";
