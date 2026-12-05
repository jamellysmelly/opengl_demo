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
// oriented. It holds no GL state of its own — update_view() recomputes the
// MVP matrix from its current parameters and uploads it to the active
// shader.

class Engine;

// The supported rotation axes. glm::rotate() expects a *normalized* axis,
// so these are unit vectors (the old code used (0.5, 0, 0) which rotated
// about a non-unit axis and produced subtly wrong rotations).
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
// frame in update_view(); they must not be given in-class initializers that
// depend on other members, because glm calls are not constant expressions
// (that was the source of the old uninitialized-memory crash).
class Camera {
  public:
    // The camera's three adjustable parameters (all edited from the GUI):
    // how far around the current axis the scene is rotated (radians,
    // 0..2*PI), which axis to rotate about, and where the camera sits.
    float current_rotate_angle = rotate_angle_min;
    glm::vec3 current_rotate_axis = CameraAxis::Y;
    glm::vec3 current_trans_vec = glm::vec3(0.0f, 0.0f, -2.0f);

    // Recomputes the MVP matrix for the current window size and uploads it
    // to the given shader program. Advances the angle if auto-rotate is on.
    void update_view(Engine *engine, uint32_t shader_program_id);

  private:
    glm::mat4 projection_ = glm::mat4(1.0f);
    glm::mat4 model_view_ = glm::mat4(1.0f);
    glm::mat4 mvp_ = glm::mat4(1.0f);
};
