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

    // Build the proving game's level (Phase 4) as the default scene: the
    // Game owns the simulation; the Scene is pure data, so this needs no
    // GL context — but it runs here, next to the other init, so the
    // Engine is fully assembled by the time the first frame draws.
    this->game.start(this->scene);

    // Initialize the audio layer (Phase 5 PoC). Never throws: a machine
    // with no audio device runs silent (the warning + the GUI's status
    // line say why). The Game plays through it; the GUI's test button and
    // volume slider read/write it.
    this->audio.init();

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

    // Sample the keyboard and gamepad after the event poll (a key or
    // button released in this frame's events is already gone from the state
    // array) and before anything reads the actions. The Platform owns the
    // pad handle (platform.hh); a null pad is fine — the keyboard drives
    // everything alone.
    this->input.update(this->platform.gamepad());

    if (event == Platform::Event::Quit) {
        this->should_run = false;
    }

    // The quit menu toggles on Escape (the keyboard path, a Platform event)
    // *or* the pad's Start button (the polled QuitMenu action). Both land on
    // the same flag, and the menu pauses the simulation while it is open
    // (see advance_simulation()). The Escape event is handled here, after
    // input.update(), so the pad's Start press is sampled first: reading
    // pressed() before the sample would use last frame's state and could
    // fire the toggle twice for one press (open, then instantly close).
    // pressed(), not down(): one open/close per press, and a held button
    // does not flicker the menu every frame.
    if (event == Platform::Event::Escape ||
        this->input.pressed(InputAction::QuitMenu)) {
        this->imgui_handler.show_close_game_popup =
            !this->imgui_handler.show_close_game_popup;
    }

    // Asset hot-reload (F5): re-read the shader and sound files from
    // disk. Both reloads are failure-tolerant (a broken edit keeps the
    // running assets and reports through the GUI's status lines), so a
    // bad file never takes the demo down. Runs once per frame, outside
    // the fixed update: reloading is I/O + GL work, not simulation.
    // pressed(), not down(): a held F5 must reload once, not every frame.
    if (this->input.pressed(InputAction::ReloadAssets)) {
        this->renderer.reload_shaders();
        this->audio.reload_sounds();
    }

    // View-mode toggle (F1): orbit <-> first person. The camera's mode is
    // plain state (camera.hh); the Engine owns the switching and the
    // pointer-lock policy (see toggle_view_mode /
    // update_camera_first_person). pressed(), not down(): the toggle must
    // fire once per press — a held key would flip the mode every frame.
    if (this->input.pressed(InputAction::ToggleViewMode)) {
        this->toggle_view_mode();
    }

    // GUI visibility toggle (F2): show/hide the whole tools GUI. It is
    // hidden at startup so the player sees the game first; F2 brings it
    // back (and hides it again) on demand. pressed(), not down(): the
    // toggle must fire once per press — a held key would flicker the GUI
    // every frame. The GUI's own state (which windows were enabled) is
    // kept, so re-showing restores it.
    if (this->input.pressed(InputAction::ToggleGui)) {
        this->imgui_handler.gui_visible = !this->imgui_handler.gui_visible;
    }

    // Advance the simulation by the wall-clock time since the last frame,
    // in fixed steps (see advance_simulation()).
    this->advance_simulation();

    // Mouse-drag orbit + wheel zoom (orbit mode; first-person takes its
    // own path — the Engine reads the Platform's per-cycle mouse state
    // and feeds it to the camera).
    if (this->camera.mode == Camera::Mode::FirstPerson) {
        this->update_camera_first_person();
    } else {
        this->update_camera_from_mouse();
    }

    // The right-stick look (both modes; gated on the GUI's nav focus —
    // see apply_gamepad_look()). Uses the frame's wall-clock time so the
    // look rate is the same at any frame rate (the camera path is
    // per-frame, not per fixed step — same as the mouse paths above).
    // Runs *before* update_matrix() below, so the camera is final for
    // this frame's draw; the NavActive gate reads the GUI state present_imgui()
    // left from last frame (the same one-frame-late dispatch the mouse
    // paths live with).
    this->apply_gamepad_look(this->last_frame_dt_s);

    // Interpolate the scene for this frame's render: blend each entity's
    // translation between the last two simulated states by the accumulator
    // fraction. The simulation's exact positions are restored afterwards
    // (Scene::interpolate), so this is purely a draw-time effect.
    this->scene.interpolate(this->interpolation_alpha);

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
    // Auto-rotate is suppressed while the mouse is dragging (the user is
    // steering the view; a spinning yaw fights the drag) and in
    // first-person mode (the camera rides the player, not an orbit).
    bool auto_rotate = this->imgui_handler.toggle_auto_rotate &&
                       this->camera.mode == Camera::Mode::Orbit &&
                       !this->mouse_dragging_;
    glm::mat4 camera_matrix = this->camera.update_matrix(
        this->platform.width(), this->platform.height(), auto_rotate);
    Renderer::Lighting lighting{this->imgui_handler.light_direction,
                                this->imgui_handler.light_colour,
                                this->imgui_handler.ambient_colour};
    this->renderer.draw_scene(this->scene, camera_matrix,
                              this->camera.model_view(), lighting);

    this->imgui_handler.present_imgui(
        SceneView{&this->scene, &this->camera, &this->game, &this->audio},
        &this->should_run);

    this->platform.present();
    this->end_frame();
}

void Engine::advance_simulation() {
    // The accumulator pattern (Gaffer On Games, "Fix Your Timestep"): keep
    // the wall-clock time not yet simulated, run whole fixed steps until
    // what is left is under one step, and hand the remainder to the render
    // as an interpolation fraction. The simulation therefore always runs
    // at exactly 60 Hz of game time regardless of the render rate.
    static std::chrono::steady_clock::time_point last =
        std::chrono::steady_clock::now();

    std::chrono::steady_clock::time_point now =
        std::chrono::steady_clock::now();
    double frame_s = std::chrono::duration<double>(now - last).count();
    last = now;

    // Publish the measured frame time for the per-frame camera paths (the
    // gamepad look multiplies its rate by it — see apply_gamepad_look()).
    // The very first frame measures ~0 (last is initialized at construction);
    // a near-zero dt simply means the look does not move that frame, which
    // is correct.
    this->last_frame_dt_s = static_cast<float>(frame_s);

    // The quit menu pauses the game: no fixed steps run while it is open
    // (the frame keeps rendering — the menu draws over a frozen scene), and
    // the accumulated time is held instead of simulated. `last` was updated
    // above, so the pause wall-clock time is simply dropped; on close the
    // accumulator is still under one step and the simulation resumes from
    // exactly where it froze — no catch-up burst.
    if (this->imgui_handler.show_close_game_popup) {
        this->interpolation_alpha = 0.0f;
        return;
    }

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

    // How far into the *next* step we are: the render interpolates the
    // entities between their previous and current states by this fraction
    // (Scene::interpolate, called just before drawing).
    this->interpolation_alpha =
        static_cast<float>(this->accumulator_s / fixed_timestep_s);
}

void Engine::update(float dt) {
    // The fixed simulation step: the game reads the already-sampled input
    // and mutates the scene (movement, pickups, win state) and plays its
    // sounds. The camera's yaw is passed in so the movement actions are
    // interpreted relative to where the camera looks (see game.hh). See
    // game.hh.
    this->game.update(this->scene, this->input, this->audio, dt,
                      this->camera.yaw);
}

void Engine::update_camera_from_mouse() {
    // The mouse's state for this frame (the Platform accumulated it during
    // the event poll). The GUI owns the mouse whenever it wants it: a drag
    // over an ImGui window must not also spin the camera, so every mouse
    // path here is gated on WantCaptureMouse being false (the flag ImGui
    // sets for exactly this dispatch decision).
    const Platform::MouseState &mouse = this->platform.mouse_state();
    if (ImGui::GetIO().WantCaptureMouse) {
        // The GUI took the mouse: end any drag in progress (the button may
        // have been released over a window the platform never saw) and
        // skip this frame's mouse work.
        this->mouse_dragging_ = false;
        return;
    }

    // Wheel zoom (both modes; see apply_wheel_zoom()).
    this->apply_wheel_zoom(mouse);

    // Left-drag orbit (orbit mode only; first-person has mouse-look
    // instead — see update_camera_first_person()).
    if (this->camera.mode != Camera::Mode::Orbit) {
        return;
    }
    if (mouse.left_pressed) {
        this->mouse_dragging_ = true;
    }
    if (this->mouse_dragging_) {
        if (mouse.left_released) {
            this->mouse_dragging_ = false;
        } else {
            constexpr float orbit_sensitivity = 0.005f; // radians per pixel
            this->camera.yaw -= mouse.motion_x * orbit_sensitivity;
            this->camera.pitch -= mouse.motion_y * orbit_sensitivity;
            this->camera.clamp_parameters();
        }
    }
}

void Engine::apply_wheel_zoom(const Platform::MouseState &mouse) {
    // Wheel zoom applies in both modes (in first-person it pulls the
    // camera back behind the player — third-person at larger distances;
    // one distance parameter covers both). Positive wheel (away from the
    // user) zooms out. The clamp lives in the camera, so an over-scroll
    // is harmless.
    constexpr float zoom_step = 0.4f; // world units per wheel tick
    if (mouse.wheel_y != 0.0f) {
        this->camera.distance += mouse.wheel_y * zoom_step;
        this->camera.clamp_parameters();
    }
}

void Engine::update_camera_first_person() {
    // The camera rides the player cube (entity 0 — the convention
    // Scene::build_game_level() establishes and the Game never removes):
    // the eye sits at the cube's head looking along its yaw. The player
    // moves under the physics layer (WASD is unchanged); the camera simply
    // follows.
    const Entity &player = this->scene.get(0);
    const Platform::MouseState &mouse = this->platform.mouse_state();

    // Mouse-look and zoom only while the GUI does not own the mouse
    // (WantCaptureMouse) — the same gate the orbit path uses. The look
    // state is the camera's own (it persists across frames; the orbit drag
    // writes the same fields, so switching modes keeps the last view
    // direction). The wheel zoom pulls the eye back behind the player: one
    // distance parameter covers first-person and the chase view (see
    // apply_wheel_zoom / the eye placement below).
    if (!ImGui::GetIO().WantCaptureMouse) {
        this->apply_wheel_zoom(mouse);
        // Mouse-look: the raw motion (pointer lock makes SDL report it even
        // at the window edge) turns the view yaw/pitch.
        //
        // The signs are *opposite* to the orbit drag's on purpose: the two
        // modes are different metaphors. Orbit is grab-the-world (drag right
        // pulls the scene right; see update_camera_from_mouse()), while
        // mouse-look is camera-steering — the standard non-inverted FPS look
        // (mouse right -> look right, mouse up -> look up). Verified against
        // the view-direction math (throwaway glm check, 2026-12-06): with
        // the old -= signs, mouse right turned the view toward -X (screen
        // left) and mouse up looked *down* — both inverted. SDL's yrel is
        // positive downward, so += on pitch means mouse up (negative yrel)
        // decreases pitch, which looks up.
        constexpr float look_sensitivity = 0.003f; // radians per pixel
        this->camera.yaw += mouse.motion_x * look_sensitivity;
        this->camera.pitch += mouse.motion_y * look_sensitivity;
        this->camera.clamp_parameters();
    }

    // The eye we want: the player's head (its origin is the cube's centre;
    // the head sits half a unit above it), lifted a little more so the
    // cube's own top face stays out of frame while looking at the horizon,
    // and pulled back along the view direction by the wheel's distance
    // (distance_min puts the eye at the head = first-person; larger
    // distances give the chase view behind the player).
    //
    // The view direction is the world-space direction of the eye's -Z: the
    // model-view rotation is Rx(pitch)*Ry(yaw) (camera.cc), so the view
    // direction is that rotation's inverse — Ry(-yaw)*Rx(-pitch) — applied
    // to (0,0,-1).
    const glm::vec3 view_direction =
        glm::vec3(glm::rotate(glm::mat4(1.0f), -this->camera.yaw,
                              glm::vec3(0.0f, 1.0f, 0.0f)) *
                  glm::rotate(glm::mat4(1.0f), -this->camera.pitch,
                              glm::vec3(1.0f, 0.0f, 0.0f)) *
                  glm::vec4(0.0f, 0.0f, -1.0f, 0.0f));
    constexpr float eye_lift = 0.3f; // above the head, see above
    const float pull_back = this->camera.distance - distance_min;
    const glm::vec3 eye =
        player.translation + glm::vec3(0.0f, 0.5f + eye_lift, 0.0f) -
        view_direction * pull_back;

    // Place the camera so its eye lands there. The model-view
    // (T(target)*T(0,0,-distance)*R, camera.cc) puts the eye at
    // R^-1 * ((0,0,distance) - target), so solving for the target that
    // produces the eye we want is target = (0,0,distance) - R*eye. Without
    // this the eye lands at the *negative* of the target's height (the
    // floor's plane) staring at the player's back — the first working
    // draft of this path, caught by the framebuffer probe before it shipped.
    const glm::mat4 rotation =
        glm::rotate(glm::mat4(1.0f), this->camera.pitch,
                    glm::vec3(1.0f, 0.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), this->camera.yaw,
                    glm::vec3(0.0f, 1.0f, 0.0f));
    this->camera.target = glm::vec3(0.0f, 0.0f, this->camera.distance) -
                          glm::vec3(rotation * glm::vec4(eye, 0.0f));

    // The player faces where the view looks: its rotation_y tracks the
    // *negative* view yaw, so W always walks towards the screen's centre.
    // The sign comes from the two rotation conventions meeting: the view
    // direction above is Ry(-yaw)*Rx(-pitch)*(0,0,-1); at the horizon
    // (pitch 0) that is Ry(-yaw)*(0,0,-1), and the entity's model transform
    // turns the entity by Ry(rotation_y) (entity.cc), so its front is
    // Ry(rotation_y)*(0,0,-1). Matching the two needs rotation_y = -yaw
    // (verified numerically: the dot product of the view direction and the
    // player's front is 1.0 with this sign, and 0.36 with the opposite one).
    this->scene.get(0).rotation_y = -this->camera.yaw;

    // The pointer-lock policy: lock while first-person *and* the GUI does
    // not want the mouse; unlock whenever the GUI wants it (ImGui becomes
    // clickable again) or the mode leaves. SDL's lock is window-global, so
    // releasing it here is the only unlock path the engine needs — the
    // window losing focus also drops it on most platforms, and the next
    // frame re-locks if the mode is still first-person.
    const bool want_lock = !ImGui::GetIO().WantCaptureMouse;
    if (want_lock && !this->pointer_lock_held_) {
        this->pointer_lock_held_ = this->platform.set_relative_mouse_mode(true);
    } else if (!want_lock && this->pointer_lock_held_) {
        this->platform.set_relative_mouse_mode(false);
        this->pointer_lock_held_ = false;
    }
}

void Engine::apply_gamepad_look(float dt) {
    // The right stick steers the view yaw/pitch the same way the mouse
    // looks do — camera-steering, not grab-the-world — in *both* camera
    // modes. The gate is ImGui's NavActive: it is true only while a GUI
    // window holds navigation focus (and ImGui's SDL3 backend reports the
    // pad), i.e. exactly "the GUI is handling gamepad input right now" —
    // the gamepad analogue of the mouse paths' WantCaptureMouse gate.
    // ImGui has no WantCaptureGamepad flag; NavActive is the precise
    // signal. When the GUI is hidden (the default startup state) nothing
    // is focused, NavActive stays false, and the stick drives the camera;
    // with the GUI up and a window focused, the stick belongs to ImGui's
    // navigation instead.
    //
    // NavActive is read as present_imgui() left it: last frame's GUI nav
    // state (the frame order runs the camera before the GUI frame). That
    // is the same one-frame-late dispatch the mouse paths already live
    // with — WantCaptureMouse is last frame's flag too (see
    // update_camera_from_mouse()) — and a one-frame lag in handing the
    // stick over is invisible.
    if (ImGui::GetIO().NavActive) {
        return;
    }

    const glm::vec2 look = this->input.look_vector();
    if (look.x == 0.0f && look.y == 0.0f) {
        return; // Centred (or no pad): nothing to do, skip the clamp too.
    }

    // The signs match the first-person mouse-look's camera-steering
    // convention: stick right (SDL +X) turns the view right, stick down
    // (SDL +Y, "positive down") looks down. The SDL-down Y sign is exactly
    // the mouse's yrel-down sign, so this is the same += pair the
    // mouse-look path uses (see update_camera_first_person()). The rate is
    // per-second (look_speed), so the look is the same at any frame rate.
    this->camera.yaw += look.x * Input::look_speed * dt;
    this->camera.pitch += look.y * Input::look_speed * dt;
    this->camera.clamp_parameters();

    // No mode split is needed: the orbit rig places the eye from the
    // yaw/pitch/target (T·R), so writing the angles *is* the orbit turn —
    // the target stays put (the stick looks, it does not strafe the orbit
    // centre), exactly like the mouse drag. First-person re-solves the eye
    // from the yaw/pitch every frame anyway (update_camera_first_person()).
}

void Engine::toggle_view_mode() {
    if (this->camera.mode == Camera::Mode::Orbit) {
        this->camera.mode = Camera::Mode::FirstPerson;
        // Keep the current yaw (the view direction carries over from the
        // orbit — a smooth hand-off) and reset the pitch to the horizon;
        // update_camera_first_person() solves the eye placement from here
        // on (the eye rides the player's head).
        this->camera.pitch = 0.0f;
    } else {
        this->camera.mode = Camera::Mode::Orbit;
        // Restore the orbit target (the origin — the level's centre). The
        // yaw/pitch/distance stay where the player left them, so the
        // orbit resumes from the last view.
        this->camera.target = glm::vec3(0.0f);
    }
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