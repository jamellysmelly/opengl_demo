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

// The input layer (Phase 4): named actions built from polled keyboard
// state. The game asks "is MoveForward down?" — never "was scancode 51
// pressed?" — so the binding table below is the single place controls are
// defined. Pure state: no GL, no Engine knowledge, no SDL events (the keys
// are polled with SDL_GetKeyboardState, which is the right tool for held
// movement; ImGui sees the events separately through the Platform's
// listener). Gamepad is deliberately not here yet — a scope decision
// recorded in TODO.md, not an oversight.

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
};

class Input {
  public:
    // Refreshes the action states from the current keyboard. Must be called
    // once per frame, after the event poll (so a key released in the same
    // frame is seen) and before the game reads the actions. Throws
    // std::runtime_error if SDL reports no keyboard state (SDL was not
    // initialized — a programming error, not a runtime condition).
    void update();

    // True while the action's keys are held. Any action queried before the
    // first update() reads as not-down (nothing was ever sampled).
    bool down(InputAction action) const;

    // True on the frame an action's keys *first* went down (the press
    // edge), false on every other frame. Discrete actions (toggles,
    // reloads) must use this — down() stays true for the whole hold, so
    // per-frame consumers would repeat the action every frame.
    bool pressed(InputAction action) const;

    // A direction vector for the four movement actions, normalized: (0,0,0)
    // when nothing (or diagonally opposing keys) is held, unit length for
    // one direction, ~0.707 for a diagonal. The Y component is always 0 —
    // the game moves on the XZ plane. The vector is in the *camera's* frame
    // (forward = -Z, the view's direction); the Game rotates it by the
    // camera's yaw before moving the player (see game.cc). The Game
    // multiplies the result by its speed and the fixed timestep.
    glm::vec3 move_direction() const;

  private:
    // The bound scancodes per action (the whole binding table). SDL3's
    // keyboard state array is indexed by SDL_Scancode; WASD and the arrows
    // are both bound so either hand position works.
    static constexpr SDL_Scancode keys[][2] = {
        {SDL_SCANCODE_W, SDL_SCANCODE_UP},     // MoveForward
        {SDL_SCANCODE_S, SDL_SCANCODE_DOWN},   // MoveBack
        {SDL_SCANCODE_A, SDL_SCANCODE_LEFT},   // MoveLeft
        {SDL_SCANCODE_D, SDL_SCANCODE_RIGHT},  // MoveRight
        {SDL_SCANCODE_R, SDL_SCANCODE_UNKNOWN}, // Restart
        {SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN}, // Jump
        {SDL_SCANCODE_F5, SDL_SCANCODE_UNKNOWN}, // ReloadAssets
        {SDL_SCANCODE_F1, SDL_SCANCODE_UNKNOWN}, // ToggleViewMode
        {SDL_SCANCODE_F2, SDL_SCANCODE_UNKNOWN}, // ToggleGui
    };

    // The current state of each action, one bool per enum value, refreshed
    // by update().
    bool states_[static_cast<int>(InputAction::ToggleGui) + 1] = {};

    // The previous cycle's states, for pressed()'s press-edge detection.
    bool previous_states_[static_cast<int>(InputAction::ToggleGui) +
                          1] = {};
};
