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

// The virtual camera: where the viewer looks from and how the scene is
// oriented. It holds no GL state of its own and knows nothing about the
// Engine — update_matrix() recomputes the MVP from its current parameters
// and the viewport aspect, and returns it for the Renderer to upload.
//
// The camera orbits its target with two angles and a distance (yaw about
// the vertical axis, pitch above/below the horizon, distance out along the
// view direction). One rotation language covers every view the demo has —
// the GUI's sliders, auto-rotate, mouse-drag orbit, and first-person
// mouse-look — because they all just set these three numbers.

// The pitch limits (radians): just short of straight up/down, so the view
// can look almost vertically but never flips over the pole (a full 90-degree
// pitch makes the rotation degenerate).
inline constexpr float pitch_min = glm::radians(-89.0f);
inline constexpr float pitch_max = glm::radians(89.0f);

// The distance limits (world units): how far the camera may sit from its
// target. The near limit keeps the view outside the player cube (1 unit
// tall, centred on its origin); the far limit stays inside the projection's
// far plane (10 units — see update_matrix()).
inline constexpr float distance_min = 1.5f;
inline constexpr float distance_max = 9.0f;

// The camera orbits a target point: a perspective projection, a pitch
// rotation, a yaw rotation, and the placement of the eye at the given
// distance behind the target. The matrices are recomputed every frame in
// update_matrix(); they must not be given in-class initializers that depend
// on other members, because glm calls are not constant expressions.
class Camera {
  public:
    // The view modes the Engine can switch between (F1 toggles them; see
    // engine.cc). The Camera holds the mode as plain state — it does not
    // know what a player is or who pressed F1; the Engine decides when to
    // switch and feeds the mode-specific state (the player's head position
    // in FirstPerson) in each frame.
    enum class Mode {
        Orbit,       // the camera orbits its target (F1 switches to it)
        FirstPerson, // the default: the camera rides the player (the Engine
                     // sets the target and yaw every frame)
    };

    // The camera's three adjustable parameters (all edited from the GUI):
    // how far around the vertical axis the scene is turned (yaw, radians,
    // wraps after a full turn), how far above/below the horizon it looks
    // (pitch, radians, clamped to pitch_min..pitch_max), and how far the
    // eye sits from the target (distance, world units, clamped to
    // distance_min..distance_max). The target is the point the camera looks
    // at — the origin for the orbit view, the player's head in first-person
    // mode (the Engine sets it each frame; the Camera never learns where a
    // player is).
    //
    // The defaults frame the hardcoded demo level (its entities span
    // x = -1.6..1.6 — see Scene::build_demo_level()) and roughly match the
    // old axis+angle+translation camera's default view. The GUI's sliders
    // and reset button use the same numbers.
    float yaw = 0.0f;
    float pitch = 0.0f;
    float distance = 4.5f;
    glm::vec3 target = glm::vec3(0.0f);

    // The current view mode (see Mode). The Engine owns the switching.
    // First-person is the default: the game is played from the player's
    // eyes, and F1 (or the pad's Y) switches to the orbit view when wanted.
    Mode mode = Mode::FirstPerson;

    // Recomputes the MVP matrix for the current window size and returns it
    // (the Renderer uploads it). Advances the yaw if auto_rotate is on.
    //
    // auto_rotate is passed in rather than read from a member so the Camera
    // stays independent of whatever owns the toggle (today the GUI); the
    // aspect is the window's width/height in pixels.
    glm::mat4 update_matrix(int32_t window_width, int32_t window_height,
                            bool auto_rotate);

    // The model-view matrix from the last update_matrix() call (translation
    // and rotation only, no scale). The lit shader transforms its normals
    // with this matrix's upper-left 3x3; with no scale involved, that is
    // the correct normal transform (no inverse-transpose needed). Returns
    // the identity before the first update_matrix() call.
    const glm::mat4 &model_view() const { return this->model_view_; }

    // Clamps the pitch and distance into their limits (yaw wraps by a full
    // turn in update_matrix()). The Engine calls this after feeding mouse or
    // slider input in, so every write path lands in a valid state; the
    // defaults are already inside the limits.
    void clamp_parameters();

  private:
    glm::mat4 projection_ = glm::mat4(1.0f);
    glm::mat4 model_view_ = glm::mat4(1.0f);
    glm::mat4 mvp_ = glm::mat4(1.0f);
};