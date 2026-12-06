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

// ImGuiHandler's implementation: ImGui context setup/teardown and one draw
// function per window. All of them are called from present_imgui(), which
// runs once per frame (see Engine::render_one_frame()). The handler talks to
// the Platform and Renderer it was initialized against, and mutates the
// SceneView objects (Scene, Camera) passed in per frame — it never touches
// the Engine itself.

#include "imgui_handler.hh"

#include "camera.hh"
#include "entity.hh"
#include "platform.hh"
#include "polygon.hh"
#include "renderer.hh"

void ImGuiHandler::init(Platform *platform, Renderer *renderer) {
    // Set up the Dear ImGui context (a process-wide singleton) and use the
    // built-in dark theme.
    //
    // IMGUI_CHECKVERSION() verifies the compiled imgui library matches the
    // headers (version string and struct layouts). Its internal IM_ASSERT is
    // a no-op in Release builds, but the underlying function still returns
    // false on mismatch, so the return value is checked here: a mismatch
    // means undefined behaviour (mixed struct layouts across translation
    // units), worth a hard failure rather than a silent corrupt-GUI run.
    if (!IMGUI_CHECKVERSION()) {
        throw std::runtime_error(
            "ImGui version/ABI mismatch: the compiled Dear ImGui library "
            "does not match the headers (see the message above)");
    }
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // No persistent window-layout file: imgui.ini used to be written to
    // the working directory after every run (per-machine state leaking
    // into the source tree). Disabling it here means ImGui never writes
    // one — which also covers the destructor case, since ImGui's
    // shutdown-time save checks this same pointer.
    ImGui::GetIO().IniFilename = nullptr;

    // Initialize the SDL3 platform backend and the OpenGL3 renderer backend
    // against the Platform's window/context. The GL function pointers come
    // from GLAD (loaded by Platform::init()), so the backends compile
    // against the GLAD loader.
    if (!ImGui_ImplSDL3_InitForOpenGL(platform->window, platform->context)) {
        throw std::runtime_error(
            std::string("ImGui SDL3 backend init failed: ") + SDL_GetError());
    }
    if (!ImGui_ImplOpenGL3_Init(glsl_version_directive.data())) {
        throw std::runtime_error(std::string("ImGui OpenGL3 backend init "
                                             "failed: ") +
                                 SDL_GetError());
    }

    // Remember what we were initialized against, for the frame-loop readouts
    // (the swap-interval state and the GL version strings in the main window).
    this->platform_ = platform;
    this->renderer_ = renderer;

    // Enable keyboard and gamepad navigation in the GUI. The gamepad flag
    // is set even though the gamepad subsystem is opened by the Platform
    // (platform.hh), not here: ImGui's SDL3 backend opens the gamepads it
    // needs for GUI navigation itself (its own open handles — the same
    // device can be open in both places at once), so the flag just tells
    // ImGui to accept their input when it arrives.
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    this->initialized = true;
}

void ImGuiHandler::shutdown() {
    if (!this->initialized) {
        return;
    }
    // Teardown is the exact reverse of init(): backends first, then the
    // context (DestroyContext frees everything, including the font
    // texture, which needs a live GL context).
    ImGui_ImplSDL3_Shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    this->initialized = false;
}

ImGuiHandler::~ImGuiHandler() { this->shutdown(); }

void ImGuiHandler::present_close_game_popup(bool *should_run) {
    // Open the popup; this needs to be called every frame it should be up.
    ImGui::OpenPopup("Close game?");

    // Always centre the popup on first appearance.
    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal("Close game?", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Quit to desktop? (the game is paused)");
        ImGui::Separator();

        if (ImGui::Button("Resume", ImVec2(120, 0))) {
            // Close the popup explicitly rather than relying on the
            // IsPopupOpen check below to notice it went away: that check
            // depends on ImGui's internal frame ordering, and closing here
            // makes the intent explicit in both branches. The game resumes
            // with the popup closing (Engine::advance_simulation() is gated
            // on this flag).
            ImGui::CloseCurrentPopup();
        }
        // Resume gets the initial focus so Enter/keyboard navigation
        // dismisses the popup (the safer default: a stray confirm must not
        // quit the game).
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Quit", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
            *should_run = false;
        }
        ImGui::EndPopup();
    }

    // If the popup was dismissed by any other means (background click, the
    // window manager's close), reset the flag so it only reopens on the
    // next Escape/Start press. The Resume/Quit buttons close the popup
    // themselves above, so this is the fallback path, not the primary one.
    if (!ImGui::IsPopupOpen("Close game?")) {
        this->show_close_game_popup = false;
    }
}

void ImGuiHandler::present_colour_window(const SceneView &scene) {
    ImGui::Begin("Colour window");
    ImGui::Text("Manipulate the colours and more.");

    // Edit the background colour. ImGui's colour edits work on raw float
    // arrays, so cast the first three floats of the glm::vec4 (x, y, z;
    // the w is left untouched). It tints the sky's horizon (see
    // Renderer::begin_frame()), so the label says what it drives.
    ImGui::ColorEdit3("background / horizon colour",
                      (float *)&this->background_colour);

    // Lighting controls (the lit shader; the other shaders ignore the
    // light uniforms, so editing them is harmless there). The light
    // direction is the direction the light *travels* — the fragment shader
    // negates it for the dot product with the normal.
    ImGui::Separator();
    ImGui::Text("Lighting");
    ImGui::SliderFloat3("light direction", (float *)&this->light_direction,
                        -1.0f, 1.0f);
    ImGui::ColorEdit3("light colour", (float *)&this->light_colour);
    ImGui::ColorEdit3("ambient colour", (float *)&this->ambient_colour);

    // The selected entity's colour controls only make sense for the
    // solid-colour shader; the vertex-colour shader takes its colours from
    // the mesh. (Scene::selected is the GUI's edit target; the Scene window
    // changes it. Guarded because the contract allows "nothing selected".)
    if (scene.scene->selected < 0 ||
        (size_t)scene.scene->selected >= scene.scene->size()) {
        ImGui::End();
        return;
    }
    Entity &selected = scene.scene->get(scene.scene->selected);
    if (this->renderer_->current_shader ==
        &this->renderer_->solid_colour_shader) {
        // Edit the selected entity's colour.
        ImGui::ColorEdit3("entity colour", (float *)&selected.solid_colour);

        // Click to get a random colour.
        if (ImGui::Button("Random entity colour")) {
            selected.solid_colour.x = Scene::random_float();
            selected.solid_colour.y = Scene::random_float();
            selected.solid_colour.z = Scene::random_float();
            selected.solid_colour.w = 1.00f;
        }
        // Display the current solid colour as hex.
        ImGui::SameLine();
        ImGui::Text("= #%02X%02X%02X",
                    (int)(selected.solid_colour.x * 255.f),
                    (int)(selected.solid_colour.y * 255.f),
                    (int)(selected.solid_colour.z * 255.f));
    }
    // The textured shader's mode colours (the other modes take theirs from
    // solid_colour / the mesh's vertex colours, which the shader ignores).
    if (this->renderer_->current_shader ==
        &this->renderer_->textured_shader) {
        ImGui::ColorEdit3("material base colour",
                          (float *)&selected.material.base_colour);
    }
    ImGui::End();
}

void ImGuiHandler::present_camera_window(const SceneView &scene) {
    ImGui::Begin("Camera window");
    ImGui::Text("Manipulate the camera angles and more.");

    // The camera's view mode (the Engine owns the switching — F1 in the
    // game; this window only reads it).
    ImGui::Text("Mode: %s",
                scene.camera->mode == Camera::Mode::FirstPerson
                    ? "first person (F1)"
                    : "orbit");

    // Click to toggle auto-rotate.
    if (ImGui::Button("Toggle auto rotate")) {
        this->toggle_auto_rotate = !this->toggle_auto_rotate;
    }

    // The camera's three parameters as sliders. Yaw wraps after a full
    // turn; pitch is clamped just short of straight up/down (the Camera
    // clamps both — see camera.hh); distance pulls the eye back from the
    // target (larger = further; in first-person mode it pulls the camera
    // behind the player = third-person view).
    ImGui::Separator();
    ImGui::SliderFloat("yaw (deg)", &scene.camera->yaw, 0.0f,
                       glm::two_pi<float>(), "%.1f");
    ImGui::SliderFloat("pitch (deg)", &scene.camera->pitch,
                       glm::degrees(pitch_min), glm::degrees(pitch_max),
                       "%.1f");
    ImGui::SliderFloat("distance", &scene.camera->distance, distance_min,
                       distance_max, "%.2f");

    // The camera's target (the point it looks at): the origin for the
    // orbit view. First-person mode overrides it every frame (the Engine
    // feeds the player's head position in), so editing it here only has an
    // effect in orbit mode.
    ImGui::Separator();
    ImGui::Text("Target");
    ImGui::SliderFloat("x", &scene.camera->target.x, -4.0f, 4.0f);
    ImGui::SliderFloat("y", &scene.camera->target.y, -2.0f, 2.0f);
    ImGui::SliderFloat("z", &scene.camera->target.z, -4.0f, 4.0f);

    // Click to reset the view to the default that frames the hardcoded
    // level (the defaults in camera.hh).
    if (ImGui::Button("Reset view")) {
        scene.camera->yaw = 0.0f;
        scene.camera->pitch = 0.0f;
        scene.camera->distance = 4.5f;
        scene.camera->target = glm::vec3(0.0f);
    }

    ImGui::End();
}

void ImGuiHandler::present_scene_window(const SceneView &scene) {
    ImGui::Begin("Scene window");
    ImGui::Text("The scene's entities (select one to edit it).");

    Scene &s = *scene.scene;
    for (size_t i = 0; i < s.size(); ++i) {
        const Entity &entity = s.get(i);
        // Label the entity by its mesh type (the mesh pointer identifies
        // it; the level gives each type exactly one entity).
        const char *label = "entity";
        if (entity.mesh == &mesh_data_cube) {
            label = "cube";
        } else if (entity.mesh == &mesh_data_square) {
            label = "square";
        } else if (entity.mesh == &mesh_data_triangle) {
            label = "triangle";
        } else if (entity.mesh == &mesh_data_plane) {
            label = "plane";
        }
        char button_label[64];
        std::snprintf(button_label, sizeof(button_label), "%s #%zu%s", label,
                      i, (int)s.selected == (int)i ? "  (selected)" : "");
        if (ImGui::Button(button_label)) {
            s.selected = (int)i;
        }
    }

    // Edit the selected entity's transform. The sliders write the entity's
    // own fields; the Renderer composes them into the world transform each
    // frame.
    if (s.selected >= 0 && (size_t)s.selected < s.size()) {
        Entity &selected = s.get(s.selected);
        ImGui::Separator();
        ImGui::Text("Selected entity transform");
        ImGui::SliderFloat("x", &selected.translation.x, -4.0f, 4.0f);
        ImGui::SliderFloat("y", &selected.translation.y, -4.0f, 4.0f);
        ImGui::SliderFloat("z", &selected.translation.z, -4.0f, 4.0f);
        ImGui::SliderFloat("rotation (deg)", &selected.rotation_y, 0.0f,
                           glm::two_pi<float>());
        ImGui::SliderFloat("scale", &selected.scale, 0.1f, 3.0f);
    }

    ImGui::End();
}

void ImGuiHandler::present_shader_window() {
    ImGui::Begin("Shader window");
    ImGui::Text("Manipulate the shaders and more.");

    if (ImGui::Button("Solid colour shader")) {
        this->renderer_->current_shader = &this->renderer_->solid_colour_shader;
    }
    if (ImGui::Button("Vertex colour shader")) {
        this->renderer_->current_shader =
            &this->renderer_->vertex_colour_shader;
    }
    if (ImGui::Button("Lit shader")) {
        this->renderer_->current_shader = &this->renderer_->lit_shader;
    }
    if (ImGui::Button("Textured shader")) {
        this->renderer_->current_shader = &this->renderer_->textured_shader;
    }

    // The hot-reload status (asset reload, F5 or the button below): a
    // failed reload keeps the previous programs and says why here.
    ImGui::Separator();
    if (ImGui::Button("Reload shaders (F5)")) {
        this->renderer_->reload_shaders();
    }
    if (!this->renderer_->last_reload_error().empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "%s",
                           this->renderer_->last_reload_error().c_str());
    } else {
        ImGui::TextDisabled("Shaders reload from shaders/ on F5.");
    }

    ImGui::End();
}

void ImGuiHandler::present_game_window(const SceneView &scene) {
    ImGui::Begin("Game window");
    ImGui::TextUnformatted("The proving game: collect every gold square.");

    const Game &game = *scene.game;
    ImGui::Text("Collected: %d / %d", game.collected(), Game::collectible_count);
    if (game.won()) {
        ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.4f, 1.0f),
                           "You win! Press R to restart.");
    } else {
        ImGui::TextUnformatted("Move: WASD or arrows    Restart: R");
    }

    // The player's position, so a movement regression is visible at a
    // glance (the debug readout's whole purpose).
    const Entity &player = scene.scene->get(0);
    ImGui::Text("Player: (%.2f, %.2f)", player.translation.x,
                player.translation.z);

    // The audio PoC (Phase 5): a test button per sound (the demo-level
    // hook — hear a sound without playing the game) and the master
    // volume. The audio status line says whether sound can actually be
    // heard (a machine with no device runs silent, and this says why).
    ImGui::Separator();
    ImGui::TextUnformatted("Audio");
    Audio &audio = *scene.audio;
    if (!audio.ready()) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "%s",
                           audio.last_error().c_str());
    }
    if (ImGui::Button("Play pickup sound")) {
        audio.play(Sound::Pickup);
    }
    ImGui::SameLine();
    if (ImGui::Button("Play win sound")) {
        audio.play(Sound::Win);
    }
    ImGui::SliderFloat("Volume", &audio.volume, 0.0f, 1.0f, "%.2f");

    // The sound hot-reload status (F5 reloads the WAV bank too; see the
    // Shader window for the shader side).
    if (!audio.last_reload_error().empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "%s",
                           audio.last_reload_error().c_str());
    }

    ImGui::End();
}

void ImGuiHandler::present_main_window() {
    ImGui::Begin("Main window");

    // Check boxes that toggle the other windows.
    ImGui::Checkbox("Game window", &this->show_game_window);
    ImGui::Checkbox("Colour window", &this->show_colour_window);
    ImGui::Checkbox("Camera window", &this->show_camera_window);
    ImGui::Checkbox("Shader window", &this->show_shader_window);
    ImGui::Checkbox("Scene window", &this->show_scene_window);

    // Display the current OpenGL version and renderer.
    ImGui::Text("OpenGL version: %s", this->platform_->opengl_version);
    ImGui::Text("Renderer: %s", this->platform_->opengl_renderer);

    // Display the current FPS. ImGui reports Framerate = FLT_MAX on the
    // very first frame (no frame-time history yet), which would print an
    // absurd "0.000 ms/frame (340282346638528859811704183484516925440.000
    // FPS)" for one frame; show a placeholder until the counter warms up.
    float fps = ImGui::GetIO().Framerate;
    if (fps >= FLT_MAX) {
        ImGui::TextDisabled("Average: (warming up)");
    } else {
        ImGui::Text("Average: %.3f ms/frame (%.3f FPS)", 1000.0f / fps, fps);
    }

    // Frame limiting controls.
    ImGui::Checkbox("Use vsync (recommended)", &this->use_vsync);
    if (!this->use_vsync) {
        // 0 means uncapped (frame_time_budget() returns 0 for it), so the
        // slider's lower bound is 0, not 1.
        ImGui::SliderInt("Max FPS", &this->max_fps, 0, 1000);
        if (this->max_fps == 0) {
            ImGui::TextUnformatted("(0 = uncapped)");
        }
    }
    // Show the state the driver is actually using, so it is obvious whether
    // the requested mode took effect. (Engine::apply_frame_limit() issues
    // the requests; the failure flag is its report of the last attempt.)
    int32_t swap = this->platform_->query_swap_interval();
    if (this->frame_limit_set_failed) {
        // The driver refused to change the swap interval at all: say so,
        // rather than silently showing a state we never managed to set.
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
                           "Vsync: could not set (driver rejected it)");
    } else if (swap > 0) {
        ImGui::Text("Vsync: on (driver swap interval = %d)", swap);
    } else if (swap == 0) {
        ImGui::Text("Vsync: off (uncapped)");
    } else {
        ImGui::Text("Vsync: state unknown (driver reports no swap interval)");
    }

    ImGui::End();
}

void ImGuiHandler::present_imgui(const SceneView &scene, bool *should_run) {
    // Start the Dear ImGui frame. The two backend NewFrames must be called
    // in this order (OpenGL3, then SDL3) before ImGui::NewFrame, and
    // present_imgui() itself runs after the 3D scene has been drawn, so
    // the GUI lands on top of it.
    //
    // The backend NewFrame/Render pair runs *every* frame, even when the GUI
    // is hidden (gui_visible false): ImGui's frame counter and the SDL
    // backend's input state must stay in step, and skipping the whole
    // function would desynchronise them. Only the window-drawing section
    // below is gated on visibility.
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    // The close-confirmation popup draws even when the GUI is hidden: the
    // player presses Escape (or the pad's Start) to quit, and that must
    // work from a hidden GUI (the flag is set by the Engine's input
    // handling, independent of the GUI). It is the one window not gated on
    // gui_visible. While it is open the simulation is paused (see
    // Engine::advance_simulation()); the popup's Resume (or Escape/Start
    // again) closes it and the game resumes.
    if (this->show_close_game_popup) {
        this->present_close_game_popup(should_run);
    }

    // The tool windows draw only while the GUI is visible (F2 toggles it;
    // hidden at startup so the player sees the game first).
    if (this->gui_visible) {
        if (this->show_game_window) {
            this->present_game_window(scene);
        }
        if (this->show_colour_window) {
            this->present_colour_window(scene);
        }
        if (this->show_camera_window) {
            this->present_camera_window(scene);
        }
        if (this->show_shader_window) {
            this->present_shader_window();
        }
        if (this->show_scene_window) {
            this->present_scene_window(scene);
        }

        // The custom main window is always shown while the GUI is visible.
        this->present_main_window();
    }

    // Build the draw list and upload it to the GPU. The background is
    // already cleared by Renderer::begin_frame().
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ShaderProgram::log_gl_error("imgui draw");
}

double ImGuiHandler::frame_time_budget() const {
    if (this->use_vsync) {
        return 0.0; // No software limit; vsync paces the frame.
    }
    if (this->max_fps <= 0) {
        return 0.0; // Uncapped.
    }
    return 1.0 / static_cast<double>(this->max_fps);
}