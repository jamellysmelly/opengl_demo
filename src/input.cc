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

// The input layer's implementation: sampling the keyboard into named
// actions. No GL, no Engine knowledge (see input.hh for the contract).

#include "input.hh"

#include <algorithm> // std::copy (the press-edge state snapshot)

void Input::update() {
    // SDL_GetKeyboardState returns the live keyboard state array, indexed
    // by SDL_Scancode (SDL3's stable, layout-independent key ids — WASD
    // and the arrows mean the same physical keys on any layout). The array
    // is only null if SDL was never initialized, which would be a
    // programming error the Engine cannot recover from, so it throws.
    const bool *keyboard = SDL_GetKeyboardState(nullptr);
    if (keyboard == nullptr) {
        throw std::runtime_error(
            "Input::update: SDL_GetKeyboardState returned null (SDL not "
            "initialized?)");
    }
    // Remember last cycle's states for pressed()'s edge detection, before
    // this cycle overwrites them.
    std::copy(std::begin(this->states_), std::end(this->states_),
              std::begin(this->previous_states_));
    for (int i = 0; i <= static_cast<int>(InputAction::ToggleViewMode); ++i) {
        // An action is down while *any* of its bound keys is held.
        bool down = false;
        for (SDL_Scancode key : keys[i]) {
            if (key != SDL_SCANCODE_UNKNOWN && keyboard[key]) {
                down = true;
                break;
            }
        }
        this->states_[i] = down;
    }
}

bool Input::down(InputAction action) const {
    return this->states_[static_cast<int>(action)];
}

bool Input::pressed(InputAction action) const {
    int index = static_cast<int>(action);
    // Down this cycle, up last cycle: the press edge. previous_states_ is
    // all-false before the first update(), so a key already held at startup
    // fires on the first frame that samples it (the first update() copies
    // the all-false previous in before sampling, so there is no special
    // case needed).
    return this->states_[index] && !this->previous_states_[index];
}

glm::vec3 Input::move_direction() const {
    // Forward is -Z (the view's direction), right is +X — the camera's
    // frame; the Game rotates this by the camera's yaw so "forward" is
    // always where the camera looks (see game.cc). Opposing keys cancel
    // (holding W and S together moves nowhere), and the result is
    // normalized so a diagonal is not faster than a single direction.
    glm::vec3 direction(0.0f);
    if (this->down(InputAction::MoveForward)) {
        direction.z -= 1.0f;
    }
    if (this->down(InputAction::MoveBack)) {
        direction.z += 1.0f;
    }
    if (this->down(InputAction::MoveLeft)) {
        direction.x -= 1.0f;
    }
    if (this->down(InputAction::MoveRight)) {
        direction.x += 1.0f;
    }
    float length = glm::length(direction);
    if (length > 0.0f) {
        direction /= length;
    }
    return direction;
}