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

#include "includes.hh"

#include "camera.hh"
#include "imgui_handler.hh"
#include "polygon.hh"
#include "shader_program.hh"

class Engine {
  public:
    // The current platform and OpenGL version strings.
    const char *system_platform = "unknown";
    const char *opengl_version = "unknown";
    const char *opengl_renderer = "unknown";

    // The two shader programs and the one currently in use.
    ShaderProgram vertex_colour_shader;
    ShaderProgram solid_colour_shader;
    const ShaderProgram *current_shader = nullptr;

    // The vertex array and buffer objects the polygon draws into.
    uint32_t vao = 0;
    uint32_t vbo = 0;

    // The current drawable (pixel) size of the window.
    int32_t win_w = 800;
    int32_t win_h = 600;

    bool should_run = true;

    // The SDL window and GL context.
    SDL_Window *window = nullptr;
    SDL_GLContext gl_context_background = nullptr;

    // The gamepad, if one is connected.
    SDL_Gamepad *pad = nullptr;

    // The demo objects. Constructed in this order; none of them depend on
    // each other's construction, and the Engine constructor only wires them
    // up *after* all of them exist.
    Polygon polygon{};
    Camera camera{};
    ImGuiHandler imgui_handler{};

    Engine();
    ~Engine();

    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    // Handles all pending SDL events.
    void poll_events();

    // Begins a frame: applies the frame limit, updates the viewport, and
    // clears the colour and depth buffers.
    void begin_frame();

    // Ends a frame: swaps the buffers and applies software frame limiting.
    void end_frame();

  private:
    // (Re)applies the swap interval to match the GUI's frame limit mode.
    void apply_frame_limit();

    // Handles a gamepad connect/disconnect.
    void handle_gamepad_device(SDL_JoystickID instance_id, bool added);

    SDL_Event event{};

    // Whether the swap interval was last applied as vsync-on or off, so it
    // is only re-applied when the mode changes.
    bool applied_vsync = true;
};
