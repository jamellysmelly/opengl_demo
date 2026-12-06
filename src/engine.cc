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

// The orchestrator's implementation. The class contract and member
// ownership are documented in engine.hh; this file covers the frame loop
// ordering, the frame-limit policy, and the teardown order.

#include "engine.hh"

// The fixed simulation timestep (seconds per update step). The simulation
// always advances in exact 1/60 s increments; the render happens whenever
// the frame happens and interpolates between the last two simulated states
// (see advance_simulation()). Chosen as the classic "fix your timestep"
// value: fine enough that movement looks smooth, coarse enough that the
// numbers stay readable.
inline constexpr float fixed_timestep_s = 1.0f / 60.0f;

// The most simulated steps one frame may run. The accumulator is capped at
// this many steps so a stall (a debugger pause, a window drag) cannot make
// the next frame try to catch up with hundreds of updates -- the simulation
// simply falls behind, which for a toy game is the sane behaviour (the
// alternative, "spiral of death", burns the CPU trying to recover).
inline constexpr int max_update_steps_per_frame = 5;

Engine::Engine() {
    std::cout << "Initializing Engine...\n";

    // The Platform brings up SDL, the window, the GL context and GLAD, and
    // checks the driver's GL version. Everything below needs a live
    // context, so it runs only after init() succeeds.
    this->platform.init();

    // The Renderer creates the VAO/VBO and compiles the shader programs.
    // (Its constructor members are default-constructed; init() does the GL
    // work.)
    this->renderer.init();

    // Build the hardcoded level (Phase 3): the Scene is pure data, so this
    // needs no GL context — but it runs here, next to the other init, so
    // the Engine is fully assembled by the time the first frame draws.
    this->scene.build_demo_level();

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
    // Tear down the GUI *before* the GL context goes away: ImGui releases
    // its font texture, which requires a live GL context. The explicit
    // shutdown() here makes the order obvious rather than relying on member
    // destruction order alone.
    this->imgui_handler.shutdown();

    // After this body runs, the members are destroyed in reverse
    // declaration order (see engine.hh): imgui_handler, camera, scene,
    // renderer, platform. So the Renderer's ~Renderer() deletes its VAO/VBO
    // (and the shader programs delete their GL programs) while the Platform
    // still owns a live GL context — and only then does ~Platform() destroy
    // the context, the window, and SDL. Nothing GL-related may be added to
    // ~Engine() after the imgui_handler.shutdown() call without checking
    // that ordering.
}

void Engine::apply_frame_limit() {
    bool want_vsync = this->imgui_handler.use_vsync;

    // Compare the wanted state against what the driver actually reports,
    // every call: a cached "what we last applied" state can desync from the
    // driver (a failed SetSwapInterval, or a change made out of band) and
    // then never retry. The query is cheap, and querying means a transient
    // failure recovers on the next frame.
    //
    // A failed query reports -1 (unknown), treated as "not vsync": with
    // vsync wanted a SetSwapInterval is attempted (a failure sets
    // frame_limit_set_failed, which the GUI reports); with uncapped wanted,
    // -1 already matches and nothing is done.
    //
    // Known limitation: some drivers report an *adaptive* interval (also
    // -1, "follow the display's refresh") rather than failing the query, so
    // with vsync wanted the demo re-issues SetSwapInterval(1) every frame —
    // harmless (the call succeeds and the state converges). SDL's API cannot
    // distinguish the two cases, so this is accepted.
    int32_t current = this->platform.query_swap_interval();
    if (want_vsync == (current == 1)) {
        // Already in the wanted state. Clear the failure flag too: it only
        // describes the *last* attempt, and the driver now matches the
        // request, so any earlier warning is stale.
        this->imgui_handler.frame_limit_set_failed = false;
        return;
    }
    if (!this->platform.set_swap_interval(want_vsync ? 1 : 0)) {
        // Include the driver's reason: a bare "could not set" leaves the
        // user nothing to diagnose from.
        std::cerr << "Warning: could not set swap interval to "
                  << (want_vsync ? 1 : 0) << ": "
                  << this->platform.last_swap_interval_error() << "\n";
        this->imgui_handler.frame_limit_set_failed = true;
        return;
    }
    this->imgui_handler.frame_limit_set_failed = false;
}

void Engine::render_one_frame() {
    // The fixed frame order: input, fixed update, state, 3D scene, GUI,
    // present.
    Platform::Event event = this->platform.poll_events();
    if (event == Platform::Event::Quit) {
        this->should_run = false;
    } else if (event == Platform::Event::Escape) {
        this->imgui_handler.show_close_game_popup = true;
    }

    // Sample the keyboard after the event poll (a key released in this
    // frame's events is already gone from the state array) and before the
    // simulation reads it.
    this->input.update();

    // Advance the simulation by the wall-clock time since the last frame,
    // in fixed steps (see advance_simulation()). The game slice will make
    // the render interpolate between simulated states; until then the
    // simulation runs but nothing consumes its output per frame.
    this->advance_simulation();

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

    // Compute the camera's matrices and draw the whole scene with them.
    // The camera's projection * model-view places the view; each entity's
    // transform places it within the view (draw_scene composes them).
    glm::mat4 camera_matrix = this->camera.update_matrix(
        this->platform.width(), this->platform.height(),
        this->imgui_handler.toggle_auto_rotate);
    Renderer::Lighting lighting{this->imgui_handler.light_direction,
                                this->imgui_handler.light_colour,
                                this->imgui_handler.ambient_colour};
    this->renderer.draw_scene(this->scene, camera_matrix,
                              this->camera.model_view(), lighting);

    this->imgui_handler.present_imgui(SceneView{&this->scene, &this->camera},
                                      &this->should_run);

    this->platform.present();
    this->end_frame();
}

void Engine::advance_simulation() {
    // The accumulator pattern (Gaffer On Games, "Fix Your Timestep"): keep
    // the wall-clock time not yet simulated, run whole fixed steps until
    // what is left is under one step. The simulation therefore always runs
    // at exactly 60 Hz of game time regardless of the render rate.
    static std::chrono::steady_clock::time_point last =
        std::chrono::steady_clock::now();

    std::chrono::steady_clock::time_point now =
        std::chrono::steady_clock::now();
    double frame_s =
        std::chrono::duration<double>(now - last).count();
    last = now;

    // A wildly long frame (first frame after a breakpoint, a suspended
    // laptop) would ask for thousands of steps; the cap makes the
    // simulation fall behind instead of trying to catch up.
    this->accumulator_s += frame_s;
    if (this->accumulator_s >
        max_update_steps_per_frame * fixed_timestep_s) {
        this->accumulator_s = max_update_steps_per_frame * fixed_timestep_s;
    }

    while (this->accumulator_s >= fixed_timestep_s) {
        this->update(fixed_timestep_s);
        this->accumulator_s -= fixed_timestep_s;
    }
}

void Engine::update(float dt) {
    // Placeholder until the game slice lands: the fixed-timestep machinery
    // runs (the accumulator advances, this is called 60 times per second of
    // game time) but nothing simulates yet. The game slice replaces this
    // body with the Game's update call.
    (void)dt;
}

void Engine::end_frame() {
    // Software frame limiting: with vsync off, sleep until the per-frame
    // budget is reached. With vsync on, the GPU paces us and we skip the
    // sleep entirely.
    //
    // The budget is measured *after* the swap, so the achieved frame rate is
    // 1 / (budget + frame render time) — the GUI's FPS reading sits slightly
    // below max_fps. Inherent to sleeping after the present; moving the
    // sleep earlier would need a timestamp of the previous frame's end.
    double budget = this->imgui_handler.frame_time_budget();
    if (budget > 0.0) {
        std::chrono::steady_clock::time_point start =
            std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point target =
            start +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(budget));

        // Sleep all but the last ~1 ms of the budget, then spin. Pure
        // spinning burns a core at low FPS caps; pure sleeping overshoots by
        // a scheduler tick (several ms) and caps the rate far below max_fps.
        // The hybrid gets the accuracy of spinning with the CPU cost of
        // sleeping. The spin tail is short enough that a scheduler tick
        // cannot overshoot it by much.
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