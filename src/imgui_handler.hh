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

// The GUI: owns the Dear ImGui context and backend bindings, holds every
// user-visible setting the Engine and Camera read (colours, polygon type,
// camera parameters, frame limiting), and draws all windows each frame.
//
// It is constructed by the Engine but initialized later (init() needs a
// live window and GL context), and is the last thing torn down before the
// GL context is destroyed (it releases a font texture).

class Engine;

// Owns the Dear ImGui context and backend bindings, and draws all GUI
// windows.
class ImGuiHandler {
  public:
    bool show_close_game_popup = false;

    // Frame limiting: true means vsync only (default), false means a
    // software limit of max_fps, 0 means uncapped.
    bool use_vsync = true;
    int32_t max_fps = 144;

    // Window visibility toggles.
    bool show_colour_window = false;
    bool show_polygon_window = false;
    bool show_camera_window = false;
    bool show_shader_window = false;

    // Camera auto-rotate toggle.
    bool toggle_auto_rotate = true;

    // The window background colour, in 0..1 sRGB floats.
    glm::vec4 background_colour = glm::vec4(0.00f, 0.00f, 0.00f, 1.00f);

    // Default-constructs the handler (it does not touch GL or SDL). The
    // Engine constructor calls init() once the window and GL context exist.
    ImGuiHandler() = default;

    // Creates the ImGui context and initializes the backends.
    void init(Engine *engine);

    ~ImGuiHandler();

    // Tears down the ImGui context and backends. Safe to call multiple
    // times. Must be called while the GL context is still current (it
    // releases the font texture).
    void shutdown();

    ImGuiHandler(const ImGuiHandler &) = delete;
    ImGuiHandler &operator=(const ImGuiHandler &) = delete;

    // Draws all GUI windows and renders the draw data. (The background
    // colour is applied by Engine::begin_frame(), not here — the GUI is
    // drawn on top of it.)
    void present_imgui(Engine *engine);

    // Returns the per-frame time budget in seconds for the current limiter.
    // Returns 0.0 if there is no limit (uncapped).
    double frame_time_budget() const;

  private:
    // One function per window, each drawn only when its toggle is on
    // (present_imgui decides). The main window is always drawn; it is the
    // hub that switches the others on and off.
    void present_close_game_popup(Engine *engine);
    void present_colour_window(Engine *engine);
    void present_camera_window(Engine *engine);
    void present_polygon_window(Engine *engine);
    void present_shader_window(Engine *engine);
    void present_main_window(Engine *engine);

    // Whether ImGui was successfully initialized (so the destructor does
    // not tear down a context that was never created).
    bool initialized = false;
};
