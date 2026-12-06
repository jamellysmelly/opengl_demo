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

// The supported rotation axes. glm::rotate() expects a *normalized* axis,
// so these are unit vectors.
namespace CameraAxis {
inline constexpr glm::vec3 X{1.0f, 0.0f, 0.0f};
inline constexpr glm::vec3 Y{0.0f, 1.0f, 0.0f};
inline constexpr glm::vec3 Z{0.0f, 0.0f, 1.0f};
} // namespace CameraAxis

// Rotation wraps after a full turn.
inline constexpr float rotate_angle_min = 0.0f;
inline constexpr float rotate_angle_max = glm::radians(360.0f);

// The camera orbits the origin: a perspective projection, a rotation about
// the chosen axis, and a translation. The matrices are recomputed every
// frame in update_matrix(); they must not be given in-class initializers
// that depend on other members, because glm calls are not constant
// expressions.
class Camera {
  public:
    // The camera's three adjustable parameters (all edited from the GUI):
    // how far around the current axis the scene is rotated (radians,
    // 0..2*PI), which axis to rotate about, and where the camera sits.
    float current_rotate_angle = rotate_angle_min;
    glm::vec3 current_rotate_axis = CameraAxis::Y;
    glm::vec3 current_trans_vec = glm::vec3(0.0f, 0.0f, -2.0f);

    // Recomputes the MVP matrix for the current window size and returns it
    // (the Renderer uploads it). Advances the angle if auto_rotate is on.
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

  private:
    glm::mat4 projection_ = glm::mat4(1.0f);
    glm::mat4 model_view_ = glm::mat4(1.0f);
    glm::mat4 mvp_ = glm::mat4(1.0f);
};
