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

// The orchestrator: owns the Platform (window/context), the Renderer (GL
// resources), and the scene/tools objects (Camera, Polygon, ImGuiHandler),
// and drives the frame loop by wiring them together. It no longer does GL
// or SDL work itself — that lives in Platform and Renderer (see ROADMAP.md
// for the layering plan). Constructing an Engine is still the most
// crash-prone part of the program (SDL + GL + shader compile + ImGui init),
// which is why the self test constructs one first.

#include "engine.hh"

Engine::Engine() {
    std::cout << "Initializing Engine...\n";

    // The Platform brings up SDL, the window, the GL context and GLAD, and
    // checks the driver's GL version. Everything below needs a live
    // context, so it runs only after init() succeeds.
    this->platform.init();

    // The Renderer creates the VAO/VBO and compiles both shader programs.
    // (Its constructor members are default-constructed; init() does the GL
    // work.)
    this->renderer.init();

    // Initialize the GUI now that the window and GL context exist. This is
    // done *after* every other member is constructed, so the handler can
    // safely reference them. The event listener is wired here so every
    // polled SDL event reaches ImGui's backend (it needs to see input
    // before anything else acts on it).
    this->platform.set_event_listener(
        [](const SDL_Event &event) { ImGui_ImplSDL3_ProcessEvent(&event); });
    this->imgui_handler.init(&this->platform, &this->renderer);

    // Apply the default frame limit (vsync on).
    this->apply_frame_limit();

    std::cout << "Engine initialized.\n";
}

Engine::~Engine() {
    // (No "Quitting..." message here: ~Platform() prints it — one shutdown
    // line, from the layer that actually tears SDL down.)

    // Tear down the GUI *before* the GL context goes away: ImGui releases
    // its font texture, which requires a live GL context. The explicit
    // shutdown() here makes the order obvious rather than relying on member
    // destruction order alone.
    this->imgui_handler.shutdown();

    // After this body runs, the members are destroyed in reverse
    // declaration order (see engine.hh): imgui_handler, polygon, camera,
    // renderer, platform. So the Renderer's ~Renderer() deletes its VAO/VBO
    // (and its shader programs delete their GL programs) while the Platform
    // still owns a live GL context — and only then does ~Platform() destroy
    // the context, the window, and SDL. Nothing GL-related may be added to
    // ~Engine() after the imgui_handler.shutdown() call without checking
    // that ordering.
}

void Engine::apply_frame_limit() {
    bool want_vsync = this->imgui_handler.use_vsync;

    // Compare the wanted state against what the driver actually reports,
    // every call. There is deliberately no cached "what we last applied"
    // state: a cache can desync from the driver (a failed SetSwapInterval,
    // or a change made out of band by the compositor or another tool) and
    // then never retry, leaving the demo stuck in the wrong mode for the
    // rest of the run. The driver query is cheap, and querying it means a
    // transient failure recovers on the next frame instead of latching.
    //
    // A query that fails reports -1 (unknown). That is treated as "not
    // vsync": if vsync is wanted, a SetSwapInterval is attempted (and a
    // failure sets frame_limit_set_failed_, which the GUI reports); if
    // uncapped is wanted, the unknown state already matches and nothing is
    // done.
    //
    // Known limitation: some drivers report an *adaptive* swap interval
    // (also -1, meaning "follow the display's refresh") rather than failing
    // the query. On such a driver the comparison below reads "not vsync"
    // every frame, so with vsync wanted the demo re-issues SetSwapInterval(1)
    // every frame — harmless (the call succeeds and the state converges) but
    // noisy in the log if the driver rejects it. Distinguishing "query
    // failed" from "adaptive" is not possible through SDL's API, so this is
    // accepted rather than worked around.
    int32_t current = this->platform.query_swap_interval();
    if (want_vsync == (current == 1)) {
        // Already in the wanted state. Clear the failure flag too: it only
        // describes the *last* attempt, and the driver state now matches
        // the request, so any warning from an earlier failed attempt is
        // stale.
        this->imgui_handler.frame_limit_set_failed = false;
        return;
    }
    if (!this->platform.set_swap_interval(want_vsync ? 1 : 0)) {
        // Include the driver's reason: a bare "could not set" leaves the
        // user with nothing to diagnose from.
        std::cerr << "Warning: could not set swap interval to "
                  << (want_vsync ? 1 : 0) << ": "
                  << this->platform.last_swap_interval_error() << "\n";
        this->imgui_handler.frame_limit_set_failed = true;
        return;
    }
    this->imgui_handler.frame_limit_set_failed = false;
}

void Engine::render_one_frame() {
    // The fixed frame order: input, state, 3D scene, GUI, present.
    Platform::Event event = this->platform.poll_events();
    if (event == Platform::Event::Quit) {
        this->should_run = false;
    } else if (event == Platform::Event::Escape) {
        this->imgui_handler.show_close_game_popup = true;
    }

    this->platform.update_window_size();
    this->apply_frame_limit();
    this->renderer.begin_frame(this->imgui_handler.background_colour);

    // current_shader is owned by the Renderer; a null/unloaded one here
    // means it was never fully constructed. Fail loudly with a diagnostic
    // instead of drawing with a dead program.
    if (this->renderer.current_shader == nullptr ||
        !this->renderer.current_shader->loaded()) {
        throw std::runtime_error(
            "render_one_frame: no current shader program (Renderer not "
            "fully constructed?)");
    }

    // Compute the MVP and draw the current mesh with it.
    glm::mat4 mvp = this->camera.update_matrix(
        this->platform.width(), this->platform.height(),
        this->imgui_handler.toggle_auto_rotate);
    const MeshData &mesh = this->polygon.current_mesh();
    this->renderer.draw(mesh, mvp, this->polygon.solid_colour);

    this->imgui_handler.present_imgui(SceneView{&this->polygon, &this->camera},
                                      &this->should_run);

    this->platform.present();
    this->end_frame();
}

void Engine::end_frame() {
    // Software frame limiting: if vsync is off, sleep until the per-frame
    // budget is reached. With vsync on, the GPU paces us and we skip the
    // sleep entirely.
    //
    // Note the budget is measured *after* the swap, so the achieved frame
    // rate is 1 / (budget + frame render time) — the GUI's FPS reading will
    // sit slightly below max_fps. That is inherent to sleeping after the
    // present rather than before it; moving the sleep earlier would need a
    // timestamp of the previous frame's end.
    double budget = this->imgui_handler.frame_time_budget();
    if (budget > 0.0) {
        std::chrono::steady_clock::time_point start =
            std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point target =
            start +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(budget));

        // Sleep all but the last ~1 ms of the budget, then spin. Pure
        // spinning burns a full core at low FPS caps and turns every
        // schedule quantum into a syscall storm at high ones; pure sleeping
        // overshoots by a scheduler tick (several ms) and caps the rate far
        // below max_fps. The hybrid gets the accuracy of spinning with the
        // CPU cost of sleeping. The spin tail is deliberately short enough
        // that a scheduler tick cannot overshoot it by much.
        constexpr double spin_tail_s = 0.001;
        if (budget > spin_tail_s) {
            std::this_thread::sleep_for(
                std::chrono::duration<double>(budget - spin_tail_s));
        }
        while (std::chrono::steady_clock::now() < target) {
            std::this_thread::yield();
        }
    }
}