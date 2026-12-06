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
// runs once per frame (see Engine's frame loop).

#include "engine.hh"

void ImGuiHandler::init(Engine *engine) {
    // Set up the Dear ImGui context (a process-wide singleton) and use the
    // built-in dark theme.
    //
    // IMGUI_CHECKVERSION() verifies the compiled imgui library matches the
    // headers (version string and struct layouts). The macro's internal
    // IM_ASSERT is a no-op in Release builds, but the underlying function
    // still returns false on mismatch, so the return value is checked here:
    // a mismatch means undefined behaviour (mixed struct layouts across
    // translation units), which is worth a hard failure rather than a
    // silent corrupt-GUI run.
    if (!IMGUI_CHECKVERSION()) {
        throw std::runtime_error(
            "ImGui version/ABI mismatch: the compiled Dear ImGui library "
            "does not match the headers (see the message above)");
    }
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // Initialize the SDL3 platform backend and the OpenGL3 renderer backend.
    // The GL function pointers come from GLAD (see Engine), so the backends
    // compile against the GLAD loader.
    if (!ImGui_ImplSDL3_InitForOpenGL(engine->window,
                                      engine->gl_context_background)) {
        throw std::runtime_error(
            std::string("ImGui SDL3 backend init failed: ") + SDL_GetError());
    }
    if (!ImGui_ImplOpenGL3_Init(glsl_version_string.c_str())) {
        throw std::runtime_error(std::string("ImGui OpenGL3 backend init "
                                             "failed: ") +
                                 SDL_GetError());
    }

    // Enable keyboard and gamepad navigation in the GUI. The gamepad flag
    // is set even though no gamepad subsystem is opened here: ImGui's SDL3
    // backend opens gamepads itself when one is connected (see the SDL_Init
    // comment in Engine), so the flag just tells ImGui to accept their
    // input when it arrives.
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

void ImGuiHandler::present_close_game_popup(Engine *engine) {
    // Open the popup; this needs to be called every frame it should be up.
    ImGui::OpenPopup("Close game?");

    // Always centre the popup on first appearance.
    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal("Close game?", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Quit the demo?");
        ImGui::Separator();

        if (ImGui::Button("OK", ImVec2(120, 0))) {
            // Close the popup explicitly rather than relying on the
            // IsPopupOpen check below to notice it went away: that check
            // depends on ImGui's internal frame ordering, and closing here
            // makes the intent explicit in both branches.
            ImGui::CloseCurrentPopup();
            engine->should_run = false;
        }
        // OK gets the initial focus so Enter/keyboard navigation confirms
        // it (the safer default for a "really quit?" popup).
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // If the popup was dismissed by any other means (background click, the
    // window manager's close), reset the flag so it only reopens on the
    // next escape press. The OK/Cancel buttons close the popup themselves
    // above, so this is the fallback path, not the primary one.
    if (!ImGui::IsPopupOpen("Close game?")) {
        this->show_close_game_popup = false;
    }
}

void ImGuiHandler::present_colour_window(Engine *engine) {
    ImGui::Begin("Colour window");
    ImGui::Text("Manipulate the colours and more.");

    // Edit the background colour. ImGui's colour edits work on raw float
    // arrays, so cast the first three floats of the glm::vec4 (x, y, z;
    // the w is left untouched).
    ImGui::ColorEdit3("background colour", (float *)&this->background_colour);

    if (engine->current_shader == &engine->solid_colour_shader) {
        // Edit the polygon colour.
        ImGui::ColorEdit3("polygon colour",
                          (float *)&engine->polygon.solid_colour);

        // Click to get a random polygon colour.
        if (ImGui::Button("Random polygon colour")) {
            engine->polygon.rand_colour();
        }
        // Display the current solid colour as hex.
        ImGui::SameLine();
        ImGui::Text("= #%02X%02X%02X",
                    (int)(engine->polygon.solid_colour.x * 255.f),
                    (int)(engine->polygon.solid_colour.y * 255.f),
                    (int)(engine->polygon.solid_colour.z * 255.f));
    }
    ImGui::End();
}

void ImGuiHandler::present_camera_window(Engine *engine) {
    ImGui::Begin("Camera window");
    ImGui::Text("Manipulate the camera angles and more.");

    // Click a button to select the rotation axis.
    if (ImGui::Button("Rotate camera on X-axis")) {
        engine->camera.current_rotate_axis = CameraAxis::X;
    }
    if (ImGui::Button("Rotate camera on Y-axis")) {
        engine->camera.current_rotate_axis = CameraAxis::Y;
    }
    if (ImGui::Button("Rotate camera on Z-axis")) {
        engine->camera.current_rotate_axis = CameraAxis::Z;
    }

    // Display the current rotation axis.
    if (engine->camera.current_rotate_axis == CameraAxis::X) {
        ImGui::Text("Current rotation axis: X");
    } else if (engine->camera.current_rotate_axis == CameraAxis::Y) {
        ImGui::Text("Current rotation axis: Y");
    } else {
        ImGui::Text("Current rotation axis: Z");
    }

    // Click to reset the rotation.
    if (ImGui::Button("Reset rotation")) {
        engine->camera.current_rotate_axis = CameraAxis::Y;
        engine->camera.current_rotate_angle = rotate_angle_min;
    }

    // Click to toggle auto-rotate.
    if (ImGui::Button("Toggle auto rotate")) {
        this->toggle_auto_rotate = !this->toggle_auto_rotate;
    }

    // The rotation angle as radians and degrees.
    ImGui::Text("Current rotation angle (radians): %f",
                engine->camera.current_rotate_angle);
    ImGui::Text("(degrees): %f",
                glm::degrees(engine->camera.current_rotate_angle));

    // Sliders for the current camera position.
    ImGui::Text("Current position");
    ImGui::SliderFloat("x", &engine->camera.current_trans_vec.x, -4.3f, 4.3f);
    ImGui::SliderFloat("y", &engine->camera.current_trans_vec.y, -2.0f, 2.0f);
    ImGui::SliderFloat("z", &engine->camera.current_trans_vec.z, -6.0f, 0.0f);

    // Click to reset the camera position.
    if (ImGui::Button("Reset position")) {
        engine->camera.current_trans_vec = glm::vec3(0.0f, 0.0f, -2.0f);
    }

    ImGui::End();
}

void ImGuiHandler::present_polygon_window(Engine *engine) {
    ImGui::Begin("Polygon window");
    ImGui::Text("Manipulate the polygon type and more.");

    if (ImGui::Button("Triangle")) {
        engine->polygon.current_polygon = PolygonType::Triangle;
    }
    if (ImGui::Button("Square")) {
        engine->polygon.current_polygon = PolygonType::Square;
    }
    if (ImGui::Button("Cube")) {
        engine->polygon.current_polygon = PolygonType::Cube;
    }

    ImGui::End();
}

void ImGuiHandler::present_shader_window(Engine *engine) {
    ImGui::Begin("Shader window");
    ImGui::Text("Manipulate the shaders and more.");

    if (ImGui::Button("Solid colour shader")) {
        engine->current_shader = &engine->solid_colour_shader;
    }
    if (ImGui::Button("Vertex colour shader")) {
        engine->current_shader = &engine->vertex_colour_shader;
    }

    ImGui::End();
}

void ImGuiHandler::present_main_window(Engine *engine) {
    ImGui::Begin("Main window");

    // Check boxes that toggle the other windows.
    ImGui::Checkbox("Colour window", &this->show_colour_window);
    ImGui::Checkbox("Camera window", &this->show_camera_window);
    ImGui::Checkbox("Shader window", &this->show_shader_window);
    ImGui::Checkbox("Polygon window", &this->show_polygon_window);

    // Display the current OpenGL version and renderer.
    ImGui::Text("OpenGL version: %s", engine->opengl_version);
    ImGui::Text("Renderer: %s", engine->opengl_renderer);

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
    // the requested mode took effect.
    int32_t swap = engine->current_swap_interval();
    if (engine->frame_limit_set_failed()) {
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

void ImGuiHandler::present_imgui(Engine *engine) {
    // Start the Dear ImGui frame. The two backend NewFrames must be called
    // in this order (OpenGL3, then SDL3) before ImGui::NewFrame, and
    // present_imgui() itself runs after the 3D scene has been drawn, so
    // the GUI lands on top of it.
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    if (this->show_colour_window) {
        this->present_colour_window(engine);
    }
    if (this->show_camera_window) {
        this->present_camera_window(engine);
    }
    if (this->show_shader_window) {
        this->present_shader_window(engine);
    }
    if (this->show_polygon_window) {
        this->present_polygon_window(engine);
    }
    if (this->show_close_game_popup) {
        this->present_close_game_popup(engine);
    }

    // The custom main window is always shown.
    this->present_main_window(engine);

    // Build the draw list and upload it to the GPU. The background is
    // already cleared by Engine::begin_frame().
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
