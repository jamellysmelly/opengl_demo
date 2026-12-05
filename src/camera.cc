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

#include "engine.hh"

void Camera::update_view(Engine *engine, uint32_t shader_program_id) {
    // Recompute the projection from the current drawable size, so it stays
    // correct when the window is resized (45-degree vertical field of view,
    // near/far planes at 0.1 and 10 — the scene is a ~1-unit object at a
    // distance of a few units, so anything beyond 10 is irrelevant).
    float aspect =
        (engine->win_h > 0) ? static_cast<float>(engine->win_w) /
                                  static_cast<float>(engine->win_h)
                            : 1.0f;
    this->projection_ = glm::perspective(glm::radians(45.0f), aspect, 0.1f,
                                         10.0f);

    // Advance the angle before building the matrix so auto-rotation is
    // visible immediately, and wrap it to a single revolution. (0.01 rad
    // per frame is the fixed auto-rotate speed; it is deliberately not
    // scaled by frame time — the rotation is a demo effect, not
    // physics.)
    if (engine->imgui_handler.toggle_auto_rotate) {
        this->current_rotate_angle += 0.01f;
    }
    if (this->current_rotate_angle >= rotate_angle_max) {
        this->current_rotate_angle -= rotate_angle_max;
    }

    // Model view: rotate the object about the chosen axis, then move it to
    // the camera position. glm multiplies right-to-left (the rightmost
    // matrix acts on the vertex first), so the rotation happens in the
    // object's own frame and the translation places the result.
    glm::mat4 rotation =
        glm::rotate(glm::mat4(1.0f), this->current_rotate_angle,
                    this->current_rotate_axis);
    this->model_view_ =
        glm::translate(glm::mat4(1.0f), this->current_trans_vec) * rotation;

    // The combined matrix uploaded to the shader: projection last, so a
    // vertex is modelled -> placed in world/camera space -> projected.
    this->mvp_ = this->projection_ * this->model_view_;

    // Upload the MVP. The uniform is set on this program, so bind it first
    // (a uniform must be uploaded with its owning program bound, otherwise
    // the driver reports GL_INVALID_OPERATION).
    glUseProgram(shader_program_id);
    ShaderProgram::log_gl_error("before uploading MVP");
    int32_t mvp_index =
        ShaderProgram::static_uniform_location(shader_program_id, "MVP");
    glUniformMatrix4fv(mvp_index, 1, GL_FALSE, glm::value_ptr(this->mvp_));
    ShaderProgram::log_gl_error("after uploading MVP");
}
