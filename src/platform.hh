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

// The platform layer: owns the SDL video subsystem, the window, and the GL
// context, and exposes the raw platform primitives the rest of the engine is
// built on (event polling, swap interval, buffer presentation). It knows
// nothing about rendering, the scene, or the GUI — Engine (the orchestrator)
// and Renderer sit on top of it.

#pragma once

#include "includes.hh"

// Owns the SDL window and GL context, and the platform primitives built on
// them. Default-construct, then init() (which throws std::runtime_error on
// any failure). The destructor tears everything down and is safe to call
// even if init() failed partway (every resource is null-checked).
class Platform {
  public:
    // The current platform and OpenGL strings. Assigned by init() from
    // SDL_GetPlatform()/glGetString(); both return strings with
    // static/driver lifetime that outlive the Platform, so the raw pointers
    // stay valid for the Platform's whole life. "unknown" until init()
    // succeeds.
    const char *system_platform = "unknown";
    const char *opengl_version = "unknown";
    const char *opengl_renderer = "unknown";

    // The SDL window and GL context. Public because the ImGui backend needs
    // them at init time; decoupling the tools layer further is a later
    // phase, not an oversight.
    SDL_Window *window = nullptr;
    SDL_GLContext context = nullptr;

    // What poll_events() observed during a cycle. F11 (fullscreen) is
    // handled inside the platform and never surfaces as an event.
    enum class Event {
        None,   // nothing the engine cares about happened
        Quit,   // quit requested (window close, WM close, Ctrl-C)
        Escape, // the ESC key was pressed
    };

    // The mouse state of the last poll_events() cycle, for the camera's
    // mouse-drag orbit and mouse-look (the Engine reads these; the Platform
    // never learns what a camera is). The motion deltas are in *pixels*,
    // already in relative mode when pointer lock is on (SDL reports the
    // raw movement; the window-edge clamp does not apply).
    struct MouseState {
        // Motion accumulated since the last poll, in pixels.
        float motion_x = 0.0f;
        float motion_y = 0.0f;

        // Wheel accumulation since the last poll: positive = away from the
        // user (scroll up), in wheel ticks.
        float wheel_y = 0.0f;

        // The left button's state across the cycle: true while held, and
        // the pressed/released edges (a click that both pressed and
        // released within one cycle reads as both).
        bool left_held = false;
        bool left_pressed = false;
        bool left_released = false;
    };

    // The mouse state observed during the most recent poll_events() cycle.
    // Refreshed on every poll (zeroed at the start of each cycle, so a
    // missed frame cannot double-count motion).
    const MouseState &mouse_state() const { return this->mouse_; }

    // The Platform's gamepad (the first one that connected; null when none
    // is). The Platform owns it — it opens on SDL_EVENT_GAMEPAD_ADDED and
    // closes on SDL_EVENT_GAMEPAD_REMOVED — and the Input layer reads its
    // buttons/axes through it. A gamepad is optional: the demo runs fine
    // without one, so a failed open is a logged warning, never an error.
    SDL_Gamepad *gamepad() const { return this->gamepad_; }

    // Opens the gamepad with the given instance id as the Platform's
    // tracked pad (the GAMEPAD_ADDED handler). Logs a warning and leaves
    // gamepad_ null if SDL refuses (the gamepad is optional).
    void open_gamepad(SDL_JoystickID instance_id);

    // The device name of the Platform's gamepad ("" when none is
    // connected) — the console line when one connects, and the GUI's
    // readout of what it sees.
    const std::string &gamepad_name() const { return this->gamepad_name_; }

    // Requests relative mouse mode (pointer lock): the cursor is hidden,
    // grabbed to the window, and mouse motion is reported raw regardless of
    // the cursor position — the FPS mouse-look needs it. Returns false if
    // SDL refused (the SDL error text is in the message); the caller
    // degrades gracefully (mouse-look just stops working). A no-op when
    // the requested state matches the current one.
    bool set_relative_mouse_mode(bool enabled);

    // True while relative mouse mode is on (see set_relative_mouse_mode()).
    bool relative_mouse_mode() const;

    // Sets the callback invoked for every SDL event polled (the engine uses
    // it to feed ImGui's backend). Set it before the first poll_events()
    // call; an empty listener is fine (events are still consumed).
    void set_event_listener(std::function<void(const SDL_Event &)> listener);

    // Polls all pending events, invoking the listener for each, and returns
    // what the engine cares about. Quit wins over Escape if both arrive in
    // the same cycle (the run is ending either way).
    Event poll_events();

    // Queries the window's current drawable (pixel) size and points the GL
    // viewport at it — the size to render at, high-DPI handled. Must run
    // once per frame before any rendering.
    void update_window_size();
    int32_t width() const { return this->win_w_; }
    int32_t height() const { return this->win_h_; }

    // Requests a swap interval (1 = vsync, 0 = uncapped). Returns false if
    // the driver rejected it; on rejection, last_swap_interval_error()
    // carries the SDL error text for the caller's warning message. A raw
    // primitive: the policy of *when* to call it lives in
    // Engine::apply_frame_limit(), not here.
    bool set_swap_interval(int interval);

    // The swap interval the driver currently reports, or -1 if it cannot be
    // queried (which is also what some adaptive-vsync drivers report — see
    // Engine::apply_frame_limit() for how that is handled).
    int32_t query_swap_interval() const;

    // The SDL error text from the most recent failed set_swap_interval()
    // call (empty if the last call succeeded or none was made). SDL_GetError
    // is only guaranteed valid until the next SDL call, so the text is
    // copied here rather than handed out live.
    const std::string &last_swap_interval_error() const {
        return swap_interval_error_;
    }

    // Presents the rendered frame (swaps the buffers).
    void present();

    // Initializes SDL, creates the window and GL context (requesting an
    // OpenGL 4.6 core context), loads GLAD through SDL's loader, and checks
    // the driver's GL version against the supported minimum. Throws
    // std::runtime_error on any failure (the SDL or GL message is in the
    // error text).
    void init();

    // Tears everything down in reverse construction order: the GL context,
    // the window, then SDL. Safe if init() failed partway.
    ~Platform();

    // Platform holds OS resources that must not be shared or copied.
    Platform() = default;
    Platform(const Platform &) = delete;
    Platform &operator=(const Platform &) = delete;

  private:
    // Toggles fullscreen on the window (called on F11).
    void toggle_full_screen();

    // One event, reused on every poll_events() call (SDL_PollEvent fills it
    // in place).
    SDL_Event event{};

    // The first connected gamepad (null when none is connected; see
    // gamepad()). Owned by the Platform: opened on GAMEPAD_ADDED, closed on
    // GAMEPAD_REMOVED.
    SDL_Gamepad *gamepad_ = nullptr;

    // The connected gamepad's device name ("" when none; see
    // gamepad_name()). Copied at connect time because SDL_GetGamepadName()
    // is only valid while the gamepad is open.
    std::string gamepad_name_;

    // The mouse state of the last poll cycle (see MouseState above).
    MouseState mouse_{};

    // Called for every polled event; empty until set_event_listener().
    std::function<void(const SDL_Event &)> event_listener_;

    // True once SDL_Init has succeeded, so ~Platform() only calls SDL_Quit
    // when SDL was actually initialized.
    bool sdl_initialised_ = false;

    // The current drawable (pixel) size, refreshed by update_window_size().
    // The initial values are also the window's creation size.
    int32_t win_w_ = 800;
    int32_t win_h_ = 600;

    // The SDL error text from the most recent failed set_swap_interval()
    // (see last_swap_interval_error()). Copied at failure time because
    // SDL_GetError() is only valid until the next SDL call.
    std::string swap_interval_error_;
};