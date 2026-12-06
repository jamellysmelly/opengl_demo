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

// The heart of the demo: owns the SDL window, the GL context, the GLAD-
// loaded GL state, and the Camera/Polygon/ImGuiHandler objects, and drives
// the frame loop. Constructing an Engine is also the most crash-prone part
// of the program (SDL + GL + shader compile + ImGui init), which is why the
// self test constructs one first.
class Engine {
  public:
    // The current platform and OpenGL version strings. Assigned from
    // SDL_GetPlatform()/glGetString() in the constructor; both return
    // strings with static/driver lifetime that outlive the Engine, so the
    // raw pointers stay valid for the Engine's whole life.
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

    // The main-loop flag; the loop (in main.cc) runs until this is set
    // false, which happens on window close, the close-confirmation OK, or
    // the self test finishing.
    bool should_run = true;

    // The SDL window and GL context.
    SDL_Window *window = nullptr;
    SDL_GLContext gl_context_background = nullptr;

    // The demo objects. Constructed in this order; none of them depend on
    // each other's construction, and the Engine constructor only wires them
    // up *after* all of them exist.
    Polygon polygon{};
    Camera camera{};
    ImGuiHandler imgui_handler{};

    // Initializes SDL, creates the window and GL context (requesting an
    // OpenGL 4.6 core context), loads GLAD, compiles both shader programs,
    // and starts ImGui. Throws std::runtime_error on any failure (the SDL
    // or GL message is in the error text).
    Engine();

    // Tears everything down in the reverse order the constructor built it:
    // ImGui first (it releases its font texture, which needs a live GL
    // context), then GL objects, then the context, the window, and SDL.
    ~Engine();

    // Engine holds GL objects and SDL state that must not be shared or
    // copied.
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    // Handles all pending SDL events.
    void poll_events();

    // Begins a frame: applies the frame limit, updates the viewport, and
    // clears the colour and depth buffers.
    void begin_frame();

    // Ends a frame: swaps the buffers and applies software frame limiting.
    void end_frame();

    // Returns the swap interval the driver currently reports for this
    // window (1 = vsync on, 0 = uncapped), or -1 if it cannot be queried.
    int32_t current_swap_interval() const;

    // True if the most recent attempt to change the swap interval failed
    // (some drivers do not support changing it at runtime).
    bool frame_limit_set_failed() const { return frame_limit_set_failed_; }

  private:
    // (Re)applies the swap interval to match the GUI's frame limit mode.
    // Compares the wanted state against the driver's current state on every
    // call (no cached state — see the implementation for why).
    void apply_frame_limit();

    // One event, reused on every poll_events() call (SDL_PollEvent fills
    // it in place).
    SDL_Event event{};

    // True if the most recent attempt to change the swap interval failed.
    // Only ever set by a failed SDL_GL_SetSwapInterval; cleared when the
    // driver state matches the request. Relies on the default false plus
    // the apply_frame_limit() call at the end of the constructor (which
    // clears it whenever the driver matches the request): if a future
    // change ever sets it before the Engine exists, reset it here too.
    bool frame_limit_set_failed_ = false;
};
