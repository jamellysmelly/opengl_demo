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

#include "audio.hh"
#include "camera.hh"
#include "entity.hh"
#include "game.hh"
#include "polygon.hh"

// The GUI (the tools layer): owns the Dear ImGui context and backend
// bindings, holds every user-visible setting the Engine and Camera read
// (colours, lighting, camera parameters, frame limiting), and draws all
// windows each frame.
//
// It is constructed by the Engine but initialized later (init() needs a
// live window and GL context), and is the last thing torn down before the
// GL context is destroyed (it releases a font texture). It talks to the
// Platform (for the window/context at init, the swap-interval readout and
// the GL version strings) and the Renderer (for the shader selection)
// rather than to the Engine, so the tools layer does not depend on the
// orchestrator. The one thing it cannot avoid touching is the Engine's
// should_run flag (the close popup's OK button sets it); that arrives as an
// out-pointer per present_imgui() call, keeping the dependency to a bool
// rather than an Engine&.

class Platform;
class Renderer;

// The scene objects the GUI edits, passed in per frame by the Engine (which
// owns them). A narrow view — not the Engine — so the tools layer does not
// depend on the orchestrator. The pointers are the Engine's members, so
// they stay valid for the Engine's whole lifetime (well beyond any single
// present_imgui() call).
struct SceneView {
    Scene *scene = nullptr;
    Camera *camera = nullptr;
    const Game *game = nullptr;
    Audio *audio = nullptr;
};

// Owns the Dear ImGui context and backend bindings, and draws all GUI
// windows (see the file header for the layering contract).
class ImGuiHandler {
  public:
    bool show_close_game_popup = false;

    // Frame limiting: true means vsync only (default), false means a
    // software limit of max_fps, 0 means uncapped.
    bool use_vsync = true;
    int32_t max_fps = 144;

    // Window visibility toggles.
    bool show_colour_window = false;
    bool show_scene_window = false;
    bool show_camera_window = false;
    bool show_shader_window = false;
    bool show_game_window = true;

    // The master GUI visibility (F2 toggles it). False at startup so the
    // player sees the game first; the GUI is the developer/tools surface,
    // not something a player needs on launch. When false, present_imgui()
    // draws no tool windows — only the close-confirmation popup still draws
    // (so Escape-quit works from a hidden GUI). The per-window show_* flags
    // above keep their values across hide/show, so re-showing the GUI
    // restores whatever was enabled.
    bool gui_visible = false;

    // Camera auto-rotate toggle. Defaults off: the default scene is the
    // proving game, and an orbiting camera fights a player-controlled
    // cube (the GUI can still turn it on to inspect the scene).
    bool toggle_auto_rotate = false;

    // The window background colour, in 0..1 sRGB floats.
    glm::vec4 background_colour = glm::vec4(0.00f, 0.00f, 0.00f, 1.00f);

    // Lighting (the lit shader): the direction the light travels (eye
    // space; the fragment shader negates it for the dot product) and the
    // diffuse/ambient light colours, all in 0..1 floats. Edited from the
    // GUI's Colour window; uploaded per draw by Renderer::draw_scene().
    glm::vec3 light_direction = glm::vec3(-0.3f, -0.3f, -1.0f);
    glm::vec3 light_colour = glm::vec3(1.0f, 1.0f, 1.0f);
    glm::vec3 ambient_colour = glm::vec3(0.1f, 0.1f, 0.1f);

    // Default-constructs the handler (it does not touch GL or SDL). The
    // Engine constructor calls init() once the window and GL context exist.
    ImGuiHandler() = default;

    // Creates the ImGui context and initializes the backends against the
    // given Platform's window/context. Throws std::runtime_error on any
    // failure.
    void init(Platform *platform, Renderer *renderer);

    ~ImGuiHandler();

    // Tears down the ImGui context and backends. Safe to call multiple
    // times. Must be called while the GL context is still current (it
    // releases the font texture).
    void shutdown();

    ImGuiHandler(const ImGuiHandler &) = delete;
    ImGuiHandler &operator=(const ImGuiHandler &) = delete;

    // Draws all GUI windows and renders the draw data. The scene objects it
    // edits (scene, camera) are passed in by the Engine, which owns them;
    // the handler mutates them but does not own them. should_run is the
    // Engine's main-loop flag, passed as a pointer so the close popup's OK
    // button can end the run without the handler knowing the Engine exists.
    // (The background colour is applied by Renderer::begin_frame(), not
    // here — the GUI is drawn on top of it.)
    void present_imgui(const SceneView &scene, bool *should_run);

    // Returns the per-frame time budget in seconds for the current limiter.
    // Returns 0.0 if there is no limit (uncapped).
    double frame_time_budget() const;

    // True if the most recent attempt to change the swap interval failed
    // (some drivers do not support changing it at runtime). Owned here
    // because the GUI is the only consumer (the orange "could not set"
    // line); Engine::apply_frame_limit() is the only writer.
    bool frame_limit_set_failed = false;

  private:
    // One function per window, each drawn only when its toggle is on
    // (present_imgui decides). The main window is always drawn; it is the
    // hub that switches the others on and off.
    // The game readout: collected count, win state, and the controls —
    // the debug surface for the proving game (the GUI's role in Phase 4).
    // Also hosts the audio PoC controls (Phase 5): the test-sound button
    // and the volume slider.
    void present_game_window(const SceneView &scene);

    void present_close_game_popup(bool *should_run);
    void present_colour_window(const SceneView &scene);
    void present_camera_window(const SceneView &scene);
    void present_scene_window(const SceneView &scene);
    void present_shader_window();
    void present_main_window();

    // Whether ImGui was successfully initialized (so the destructor does
    // not tear down a context that was never created).
    bool initialized = false;

    // The Platform and Renderer the GUI was initialized against (for the
    // window/context at init and the swap-interval + GL-version readouts).
    // Set by init(); null until then. The Engine owns both and outlives
    // the GUI, so these stay valid for the GUI's lifetime.
    Platform *platform_ = nullptr;
    Renderer *renderer_ = nullptr;
};