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

#include <type_traits> // std::extent_v (the binding-table row-count static_assert)

// The input layer (Phase 4): named actions built from the *polled* state of
// two devices — the keyboard and the gamepad. The game asks "is MoveForward
// down?" — never "was scancode 51 pressed?" — so the binding table below is
// the single place controls are defined. Every action binds on keyboard
// *and* gamepad: the keyboard binds scancodes (WASD, arrows, the function
// keys), the pad binds Xbox-layout buttons (A jumps, B restarts, X toggles
// the GUI, Y the view mode, Start the quit menu, the D-pad walks), and an
// action is down while any of its bindings is active — so either device
// alone drives every action, and both together simply OR. Two actions are
// keyboard-only on the pad side: QuitMenu (Escape arrives as a Platform
// *event* — the Engine toggles the quit menu on it directly — while the
// pad's Start binds here like every other button) and ReloadAssets (F5;
// Start used to reload, but it is the quit menu now). Pure state: no GL, no
// Engine knowledge, no SDL events (the keyboard is polled with
// SDL_GetKeyboardState, the pad with SDL_GetGamepadButton — the right tools
// for held movement; ImGui sees the events separately through the
// Platform's listener, and the Engine gates the game's pad use on
// io.NavActive so the GUI and the game never fight over the pad).
//
// The sticks (left = movement, right = camera look) are analog, not
// actions: they are sampled into their own state with a deadzone, and
// move_direction() blends the left stick with the digital movement
// actions.

// The named actions the game understands. Movement covers the XZ plane:
// the actions map to a direction in the *camera's* frame (W = forward,
// where the camera looks) — the Game rotates the direction by the camera's
// yaw before moving the player (see game.cc), so "forward" is always where
// the view points, not a fixed scene axis.
enum class InputAction {
    MoveForward,
    MoveBack,
    MoveLeft,
    MoveRight,
    Restart,
    Jump,
    ReloadAssets,
    ToggleViewMode, // F1: orbit <-> first person (the camera's modes)
    ToggleGui,      // F2: show/hide the whole GUI (hidden at startup)
    QuitMenu,       // Escape / pad Start: the quit menu (which pauses the game)
};

class Input {
  public:
    // The stick deadzone in SDL axis units (|axis| <= this reads as
    // centred). SDL's own gamepad docs suggest 8000 (~24% travel); the
    // same number keeps the stick from drifting when the thumb rests near
    // the centre.
    static constexpr Sint16 stick_deadzone = 8000;

    // The right-stick camera-look gain in radians per second at full
    // deflection (the Engine multiplies by the frame time). Chosen so a
    // full-push look crosses the screen in roughly a second — quick enough
    // to feel responsive, slow enough to steer.
    static constexpr float look_speed = 6.0f;

    // Refreshes the action states from the current keyboard and gamepad.
    // `gamepad` is the Platform's tracked pad (platform.hh) or null when
    // none is connected — a null pad is fine: the keyboard drives every
    // action alone. Must be called once per frame, after the event poll (so
    // a key or button released in the same frame is seen) and before the
    // game reads the actions. Throws std::runtime_error if SDL reports no
    // keyboard state (SDL was not initialized — a programming error, not a
    // runtime condition).
    void update(SDL_Gamepad *gamepad);

    // True while the action's bindings (keys or gamepad buttons) are held.
    // Any action queried before the first update() reads as not-down
    // (nothing was ever sampled).
    bool down(InputAction action) const;

    // True on the frame an action's bindings *first* went down (the press
    // edge), false on every other frame. Discrete actions (toggles,
    // reloads) must use this — down() stays true for the whole hold, so
    // per-frame consumers would repeat the action every frame.
    bool pressed(InputAction action) const;

    // A direction vector for the movement, normalized: (0,0,0) when
    // nothing (or diagonally opposing bindings) is held, unit length for
    // one direction, ~0.707 for a diagonal. The Y component is always 0 —
    // the game moves on the XZ plane. The vector is in the *camera's* frame
    // (forward = -Z, the view's direction); the Game rotates it by the
    // camera's yaw before moving the player (see game.cc). The Game
    // multiplies the result by its speed and the fixed timestep.
    //
    // The analog left stick is blended in *after* the digital actions: its
    // magnitude scales the result (a half-pushed stick moves at half
    // speed), and its axes share the camera's sign convention (stick up =
    // forward), so a stick-driven diagonal is not faster than a single
    // direction. Keys and stick together simply add up.
    glm::vec3 move_direction() const;

    // The right stick's normalized look vector for this frame (each axis
    // about -1..1, 0 inside the deadzone; y is positive *down*, SDL's
    // convention — the Engine flips it for the pitch). Zero when no pad is
    // connected. The Engine multiplies by look_speed and the frame time.
    glm::vec2 look_vector() const { return this->look_; }

  private:
    // The deadzone + rescale one raw SDL axis (-32768..32767) to about
    // -1..1: inside the deadzone it reads as 0, outside it is rescaled so
    // the deadzone edge maps to 0 and full deflection to 1.0 (the stick's
    // relative travel stays linear past the deadzone — a half-push is half
    // speed, the feel a player expects).
    static float deadzone_axis(Sint16 raw);

    // The bound scancodes per action (the keyboard half of the binding
    // table). SDL3's keyboard state array is indexed by SDL_Scancode; WASD
    // and the arrows are both bound so either hand position works. The
    // array is parallel to InputAction (one row per action;
    // SDL_SCANCODE_UNKNOWN = unbound).
    static constexpr SDL_Scancode keys[][2] = {
        {SDL_SCANCODE_W, SDL_SCANCODE_UP},   // MoveForward
        {SDL_SCANCODE_S, SDL_SCANCODE_DOWN}, // MoveBack
        {SDL_SCANCODE_A, SDL_SCANCODE_LEFT}, // MoveLeft
        {SDL_SCANCODE_D, SDL_SCANCODE_RIGHT}, // MoveRight
        {SDL_SCANCODE_R, SDL_SCANCODE_UNKNOWN}, // Restart
        {SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN}, // Jump
        {SDL_SCANCODE_F5, SDL_SCANCODE_UNKNOWN}, // ReloadAssets
        {SDL_SCANCODE_F1, SDL_SCANCODE_UNKNOWN}, // ToggleViewMode
        {SDL_SCANCODE_F2, SDL_SCANCODE_UNKNOWN}, // ToggleGui
        {SDL_SCANCODE_UNKNOWN,
         SDL_SCANCODE_UNKNOWN}, // QuitMenu: Escape arrives as a Platform
                                // event (SDL's key state is not events);
                                // only the pad's Start binds here
    };

    // The bound gamepad buttons per action (the pad half of the binding
    // table), the Xbox layout: A jumps, B restarts, X toggles the GUI, Y
    // toggles the view mode, Start opens the quit menu, and the D-pad
    // walks. Parallel to InputAction, like keys[];
    // SDL_GAMEPAD_BUTTON_INVALID (-1) = unbound. Every action the keyboard
    // has, the pad has too — except ReloadAssets (F5 is keyboard-only;
    // Start is the quit menu now).
    static constexpr SDL_GamepadButton buttons[][2] = {
        {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_INVALID},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_INVALID},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_INVALID},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_INVALID},
        {SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_INVALID}, // B: restart
        {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID}, // A: jump
        {SDL_GAMEPAD_BUTTON_INVALID,
         SDL_GAMEPAD_BUTTON_INVALID}, // ReloadAssets: keyboard-only (F5), like
                                      // QuitMenu below — the pad has no reload
        {SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_INVALID}, // Y: view
        {SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_INVALID}, // X: GUI
        {SDL_GAMEPAD_BUTTON_START,
         SDL_GAMEPAD_BUTTON_INVALID}, // QuitMenu: Start opens the quit menu
    };

    // Compile-time guard: buttons[] (and keys[]) must stay exactly one row
    // per InputAction. The sampling loop in input.cc indexes both up to
    // QuitMenu, so a short table reads past the end into adjacent .rodata —
    // which once made QuitMenu silently sample whatever zero byte followed
    // the table (zero = SDL_GAMEPAD_BUTTON_SOUTH, so every A press also
    // toggled the pause menu). A missing row is a silent, layout-dependent
    // bug; this turns it into a build error instead.
    static_assert(std::extent_v<decltype(buttons)> ==
                      static_cast<size_t>(InputAction::QuitMenu) + 1,
                  "buttons[] must have one row per InputAction (see the "
                  "comment above the table)");
    static_assert(std::extent_v<decltype(keys)> ==
                      static_cast<size_t>(InputAction::QuitMenu) + 1,
                  "keys[] must have one row per InputAction (see the comment "
                  "above the table)");

    // The current state of each action, one bool per enum value, refreshed
    // by update().
    bool states_[static_cast<int>(InputAction::QuitMenu) + 1] = {};

    // The previous cycle's states, for pressed()'s press-edge detection.
    bool previous_states_[static_cast<int>(InputAction::QuitMenu) + 1] = {};

    // The right stick, deadzoned and normalized (see look_vector()).
    glm::vec2 look_{};

    // The left stick, deadzoned and normalized (the movement analog; see
    // move_direction()). Sampled in update() alongside look_.
    glm::vec2 move_stick_{};
};
