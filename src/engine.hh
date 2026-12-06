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
#include "imgui_handler.hh"
#include "input.hh"
#include "platform.hh"
#include "polygon.hh"
#include "renderer.hh"

// The fixed simulation timestep (seconds per update step). The simulation
// always advances in exact 1/60 s increments; the render happens whenever
// the frame happens and interpolates between the last two simulated states
// (see Engine::advance_simulation()). Chosen as the classic "fix your
// timestep" value: fine enough that movement looks smooth, coarse enough
// that the numbers stay readable. Lives in the header because the selftest
// drives the update path directly with it.
inline constexpr float fixed_timestep_s = 1.0f / 60.0f;

// The most simulated steps one frame may run. The accumulator is capped at
// this many steps so a stall (a debugger pause, a window drag) cannot make
// the next frame try to catch up with hundreds of updates -- the simulation
// simply falls behind, which for a toy game is the sane behaviour (the
// alternative, "spiral of death", burns the CPU trying to recover).
inline constexpr int max_update_steps_per_frame = 5;

// The orchestrator: owns the Platform (SDL window + GL context), the
// Renderer (GL resources + draw calls), and the scene/tools objects
// (Camera, Scene, ImGuiHandler), and drives the frame loop by wiring
// them together. It does no GL or SDL work itself. Constructing an Engine
// is the most crash-prone part of the program (SDL + GL + shader compile +
// ImGui init), which is why the self test constructs one first.
class Engine {
  public:
    // The main-loop flag; the loop (in main.cc) runs until this is set
    // false, which happens on window close, the close-confirmation OK, or
    // the self test finishing.
    bool should_run = true;

    // The demo objects. Declaration order matters for teardown: members
    // are destroyed in reverse order, so the Platform (which owns the GL
    // context) is declared *last* and destroyed last — every GL resource
    // above it is deleted while the context is still alive.
    Platform platform{};
    Renderer renderer{};
    Scene scene{};
    Camera camera{};
    Input input{};
    Game game{};
    // Audio owns an SDL resource (the output stream), so it must be
    // destroyed *before* the Platform (members destroy in reverse
    // declaration order; the Platform is declared last precisely so it
    // outlives everything SDL-touching — same rule as the Renderer).
    Audio audio{};
    ImGuiHandler imgui_handler{};

    // Initializes the Platform and Renderer, wires the event listener and
    // the GUI, and applies the default frame limit. Throws
    // std::runtime_error on any failure (the SDL or GL message is in the
    // error text).
    Engine();

    // Tears everything down: the GUI first (it releases its font texture,
    // which needs a live GL context), then — via member destruction in
    // reverse declaration order — the Renderer's GL objects, then the
    // Platform's context/window/SDL. See the implementation for the exact
    // ordering.
    ~Engine();

    // Engine holds OS and GL resources that must not be shared or copied.
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    // Renders one full frame in the fixed order the frame must happen:
    // input, fixed update, state, 3D scene, GUI, present, frame limit.
    // Called once per iteration of the main loop. Throws
    // std::runtime_error if the Renderer has no usable shader program.
    void render_one_frame();

  private:
    // Advances the fixed-timestep simulation: samples the wall clock, runs
    // as many fixed updates as the accumulated time allows (capped so a
    // stall cannot spawn an update avalanche). The render interpolates
    // between simulated states in the game slice; nothing consumes that
    // yet, so there is no return value. The measured wall-clock frame time
    // is stored in last_frame_dt_s for the per-frame camera paths (the
    // gamepad look is rate-independent; see apply_gamepad_look()).
    void advance_simulation();

    // One fixed update step (dt seconds): reads the input and moves the
    // simulation forward by exactly that much. The Game owns what "moves
    // forward" means; today this is a placeholder until the game slice
    // lands.
    void update(float dt);

    // Feeds the Platform's per-cycle mouse state into the camera:
    // left-drag orbits (yaw/pitch), the wheel zooms (distance). Gated on
    // ImGui's WantCaptureMouse so a GUI drag does not also spin the
    // camera. Orbit mode only; first-person has its own path (see
    // update_camera_first_person()).
    void update_camera_from_mouse();

    // The wheel zoom, shared by both camera paths (the orbit drag and the
    // first-person mouse-look each read the mouse state themselves; the
    // zoom is the one thing they do identically).
    void apply_wheel_zoom(const Platform::MouseState &mouse);

    // The first-person camera path: the camera rides the player cube's
    // head looking along its yaw, mouse-look (pointer lock) sets the view
    // yaw/pitch, and the pointer lock is released whenever the GUI wants
    // the mouse (WantCaptureMouse) so ImGui stays clickable. Called every
    // frame while the mode is FirstPerson; the mode switch itself lives
    // in render_one_frame() (the F1 action).
    void update_camera_first_person();

    // The gamepad's right-stick look, applied in *both* camera modes (the
    // stick steers the view yaw/pitch the same way the mouse does —
    // camera-steering, not grab-the-world). Gated on ImGui's NavActive:
    // when the GUI has gamepad navigation focus, the stick belongs to the
    // GUI, not the camera (the same dispatch rule WantCaptureMouse gives
    // the mouse). `dt` is the frame time in seconds (the look is
    // rate-independent).
    void apply_gamepad_look(float dt);

    // Switches the camera's view mode (F1). Entering first-person keeps the
    // current yaw (the view direction carries over) and resets the pitch to
    // the horizon; leaving it restores the orbit target (the origin). The
    // pointer lock is managed per frame by update_camera_first_person(),
    // not here.
    void toggle_view_mode();

    // True while the pointer lock is held for first-person mouse-look
    // (the Engine owns the request; the Platform owns the state). Only
    // the Engine writes it; the per-frame policy in
    // update_camera_first_person() reads it to avoid re-issuing the SDL
    // call every frame.
    bool pointer_lock_held_ = false;
    // (Re)applies the swap interval to match the GUI's frame limit mode.
    // Compares the wanted state against the driver's current state on every
    // call (no cached state — see the implementation for why).
    void apply_frame_limit();

    // The software frame limiter: sleeps/spins until the per-frame budget
    // is reached (see the implementation for the budget-measurement
    // reasoning). No-op when vsync or uncapped.
    void end_frame();

    // Wall-clock time not yet simulated, in seconds (the fixed-timestep
    // accumulator; see advance_simulation()).
    double accumulator_s = 0.0;

    // The wall-clock time of the last measured frame, in seconds
    // (advance_simulation()). The per-frame camera paths (the gamepad
    // look) multiply their rates by it so the result is the same at any
    // frame rate.
    float last_frame_dt_s = 0.0f;

    // How far into the next fixed step the render should interpolate
    // (0..1; set by advance_simulation(), consumed by the render).
    float interpolation_alpha = 0.0f;

    // True while the left mouse button is held down over the 3D view (the
    // orbit drag; see update_camera_from_mouse()). Only the Engine writes
    // it; render_one_frame() reads it to suppress auto-rotate mid-drag.
    bool mouse_dragging_ = false;
};