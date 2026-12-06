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

// The scene layer's implementation: the entity transform and the hardcoded
// level. Pure data — no GL, no Engine knowledge (the Renderer draws the
// Scene; the Engine builds it once). See entity.hh for the contract.

#include "entity.hh"

glm::mat4 Entity::transform() const {
    // Compose in the usual order: scale first, then rotate about Y, then
    // translate (glm multiplies right-to-left, so the rightmost matrix acts
    // on the vertex first). The rotation axis is Y because the demo's
    // objects spin about their vertical axis; a full per-axis rotation
    // would need quaternion or Euler storage that the flat-list readability
    // rule rules out.
    glm::mat4 result = glm::translate(glm::mat4(1.0f), this->translation);
    result = result *
             glm::rotate(glm::mat4(1.0f), this->rotation_y, CameraAxis::Y);
    result = result * glm::scale(glm::mat4(1.0f), glm::vec3(this->scale));
    return result;
}

size_t Scene::add(const Entity &entity) {
    this->entities_.push_back(entity);
    return this->entities_.size() - 1;
}

const Entity &Scene::get(size_t index) const {
    if (index >= this->entities_.size()) {
        throw std::out_of_range("Scene::get: entity index " +
                                std::to_string(index) + " out of range (the "
                                "scene has " +
                                std::to_string(this->entities_.size()) +
                                " entities)");
    }
    return this->entities_[index];
}

Entity &Scene::get(size_t index) {
    if (index >= this->entities_.size()) {
        throw std::out_of_range("Scene::get: entity index " +
                                std::to_string(index) + " out of range (the "
                                "scene has " +
                                std::to_string(this->entities_.size()) +
                                " entities)");
    }
    return this->entities_[index];
}

void Scene::build_demo_level() {
    this->entities_.clear();

    // The hardcoded level: one of each polygon type, arranged as a small
    // still life around the origin. The meshes are the static tables in
    // polygon.cc (shared, immutable), so the entities only carry pointers
    // to them.
    //
    // Colours are chosen so each shader path shows something distinct:
    // the cube uses per-vertex colour (the vertex-colour shader's path),
    // the square a solid colour (the solid-colour shader's path), and the
    // triangle a tinted material (the textured shader's path).

    Entity cube;
    cube.mesh = &mesh_data_cube;
    cube.translation = glm::vec3(-1.6f, 0.0f, 0.0f);
    cube.scale = 1.0f;
    this->add(cube);

    Entity square;
    square.mesh = &mesh_data_square;
    square.translation = glm::vec3(0.0f, 0.0f, 0.0f);
    square.scale = 1.2f;
    square.solid_colour = glm::vec4(0.9f, 0.4f, 0.1f, 1.0f);
    this->add(square);

    Entity triangle;
    triangle.mesh = &mesh_data_triangle;
    triangle.translation = glm::vec3(1.6f, 0.0f, 0.0f);
    triangle.scale = 1.0f;
    triangle.material.base_colour = glm::vec3(0.4f, 0.9f, 1.0f);
    this->add(triangle);

    // The first entity is selected by default (the GUI edits it).
    this->selected = 0;
}

float Scene::random_float() {
    // One generator per thread, seeded once from the device: the only
    // consumer is the GUI's random colour button (a user-triggered, rare
    // event), so reseeding per call would buy nothing and thread_local
    // keeps the call cheap.
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> distribution(0.0f, 1.0f);
    return distribution(rng);
}