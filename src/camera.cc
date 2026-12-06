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

// Camera's implementation: the MVP recomputation. Pure math — no GL calls,
// no Engine knowledge (the Renderer uploads the result).

#include "camera.hh"

#include <glm/gtc/constants.hpp> // glm::two_pi (the yaw wrap)

glm::mat4 Camera::update_matrix(int32_t window_width, int32_t window_height,
                                bool auto_rotate) {
    // Recompute the projection from the current drawable size, so it stays
    // correct when the window is resized (45-degree vertical field of view,
    // near/far planes at 0.1 and 10 — the scene is a ~1-unit object at a
    // distance of a few units, so anything beyond 10 is irrelevant). A
    // non-positive height (a minimised window) falls back to a square
    // aspect rather than dividing by zero.
    float aspect = (window_height > 0) ? static_cast<float>(window_width) /
                                             static_cast<float>(window_height)
                                       : 1.0f;
    this->projection_ =
        glm::perspective(glm::radians(45.0f), aspect, 0.1f, 10.0f);

    // Advance the yaw before building the matrix so auto-rotation is visible
    // immediately, and wrap it to a single revolution. (0.01 rad per frame
    // is the fixed auto-rotate speed; it is deliberately not scaled by frame
    // time — the rotation is a demo effect, not physics.)
    if (auto_rotate) {
        this->yaw += 0.01f;
    }
    if (this->yaw >= glm::two_pi<float>()) {
        this->yaw -= glm::two_pi<float>();
    } else if (this->yaw < 0.0f) {
        this->yaw += glm::two_pi<float>();
    }

    // Model view: the eye sits at the target and looks back along +Z after
    // the rotations, so the composition (glm multiplies right-to-left, the
    // rightmost matrix acts on the vertex first) is: place the scene at the
    // target, pull it back by the distance, then turn it by the yaw and the
    // pitch. A vertex at the target ends up `distance` units in front of
    // the eye (the view-space camera looks down -Z, so the pull-back is
    // *negative* Z — the sign is easy to flip and puts the whole scene
    // behind the camera); turning the yaw swings around the vertical axis,
    // the pitch looks up/down, and clamping the pitch (the Engine clamps on
    // input) keeps the view from flipping over the pole.
    glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), this->pitch,
                                     glm::vec3(1.0f, 0.0f, 0.0f)) *
                         glm::rotate(glm::mat4(1.0f), this->yaw,
                                     glm::vec3(0.0f, 1.0f, 0.0f));
    this->model_view_ = glm::translate(glm::mat4(1.0f), this->target) *
                        glm::translate(glm::mat4(1.0f),
                                       glm::vec3(0.0f, 0.0f, -this->distance)) *
                        rotation;

    // The combined matrix: projection last, so a vertex is modelled ->
    // placed in world/camera space -> projected.
    this->mvp_ = this->projection_ * this->model_view_;
    return this->mvp_;
}

void Camera::clamp_parameters() {
    // Pitch: clamp into the limits (the view can look almost straight up or
    // down but never flips over the pole).
    if (this->pitch < pitch_min) {
        this->pitch = pitch_min;
    } else if (this->pitch > pitch_max) {
        this->pitch = pitch_max;
    }
    // Distance: clamp into the limits (the near limit keeps the eye outside
    // the player cube in first-person mode; the far limit stays inside the
    // projection's far plane).
    if (this->distance < distance_min) {
        this->distance = distance_min;
    } else if (this->distance > distance_max) {
        this->distance = distance_max;
    }
}