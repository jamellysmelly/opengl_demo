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

#include <glm/trigonometric.hpp> // std::cos/std::sin (the collectible ring)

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

void Scene::remove(size_t index) {
    // Range-check first with the same message as get() (the Game removes
    // by index; a bad index is a bug worth naming).
    if (index >= this->entities_.size()) {
        throw std::out_of_range("Scene::remove: entity index " +
                                std::to_string(index) + " out of range (the "
                                "scene has " +
                                std::to_string(this->entities_.size()) +
                                " entities)");
    }
    // erase() shifts the tail down. The GUI re-fetches by index every
    // frame, so it survives the shift; the Game's collectible indices do
    // not, so it re-derives them each step (see game.cc).
    this->entities_.erase(this->entities_.begin() +
                          static_cast<ptrdiff_t>(index));
    if (this->selected >= static_cast<int>(this->entities_.size())) {
        // Clamp the selection so it never dangles past the new end (the
        // GUI checks bounds anyway, but a clamped index is friendlier).
        this->selected = this->entities_.empty()
                             ? -1
                             : static_cast<int>(this->entities_.size()) - 1;
    }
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

    // The interpolation pair starts identical (a fresh level has no
    // history to blend from).
    this->snapshot_previous();
}

void Scene::build_game_level() {
    this->entities_.clear();

    // The proving game's level (Phase 4): the player cube at the centre,
    // the arena floor under it, and the collectibles scattered around. The
    // Game (game.hh) owns the indices and the simulation; this only places
    // the pieces. The conventions the Game relies on: the player is entity
    // 0, the floor is entity 1 (never a collectible — the Game's loops
    // start at 2), and the collectibles follow in the order listed.

    Entity player;
    player.mesh = &mesh_data_cube;
    player.translation = glm::vec3(0.0f, 0.0f, 0.0f);
    player.scale = 1.0f;
    player.solid_colour = glm::vec4(0.2f, 0.6f, 1.0f, 1.0f);
    // The same colour on the material's base too: the textured shader is
    // the default (the floor's grid only reads under it — see
    // Renderer::init()), and it samples the checkerboard times the base
    // colour, ignoring solid_colour. Setting both keeps the player's
    // identity on either shader path.
    player.material.base_colour = glm::vec3(0.2f, 0.6f, 1.0f);
    this->add(player);

    // The arena floor: a large grid-textured plane so the player is not
    // floating in space. It is a normal scene entity (the flat-list design
    // needs no special case) drawn with the textured shader; the grid
    // texture tiles one cell per world unit (see the plane mesh's UVs in
    // polygon.cc). Scale 8 turns the unit quad into the 8x8 arena (the
    // physics walls bound |x|, |z| <= 4). It sits at y = -0.5 — the
    // player cube's bottom face (the cube's origin rests on the physics
    // ground at y = 0, and the cube is 1 unit tall centred on its origin)
    // — so the player reads as standing *on* the floor. The collectibles
    // (smaller, centred on y = 0) hover slightly above it, which suits
    // pickup items. Visual only: the physics ground plane is a
    // PhysicsWorld constant, independent of this mesh.
    Entity floor;
    floor.mesh = &mesh_data_plane;
    floor.translation = glm::vec3(0.0f, -0.5f, 0.0f);
    floor.scale = 8.0f;
    floor.material.texture = TextureKind::Grid;
    floor.material.base_colour = glm::vec3(0.75f, 0.80f, 0.90f);
    // Light on purpose: every mode is texture-aware, and Solid/Vertex modes
    // take their colour from solid_colour / the (white) vertex colours —
    // the default red would tint the whole grid red.
    floor.solid_colour = glm::vec4(0.75f, 0.80f, 0.90f, 1.0f);
    this->add(floor);

    // A ring of collectibles at a radius of 3 units: small gold cubes in a
    // ring, spread evenly so every direction has a target. Cubes (not flat
    // quads) so they read from every camera angle — the Game spins them
    // (see game.hh), and a flat quad would go edge-on and vanish at 90°.
    // The Game removes them on pickup.
    constexpr int collectible_count = 6;
    for (int i = 0; i < collectible_count; ++i) {
        float angle =
            glm::two_pi<float>() * static_cast<float>(i) /
            static_cast<float>(collectible_count);
        Entity collectible;
        collectible.mesh = &mesh_data_cube;
        collectible.translation =
            glm::vec3(3.0f * std::cos(angle), 0.0f, 3.0f * std::sin(angle));
        // A per-collectible starting yaw so the ring does not all begin
        // aligned (the Game advances it every step).
        collectible.rotation_y = angle;
        collectible.scale = 0.4f;
        collectible.solid_colour = glm::vec4(1.0f, 0.8f, 0.2f, 1.0f);
        // The same colour on the material's base (see the player's): the
        // gold identity must survive the textured shader's default path.
        collectible.material.base_colour = glm::vec3(1.0f, 0.8f, 0.2f);
        this->add(collectible);
    }

    // Nothing is selected: the game drives the player, not the GUI.
    this->selected = -1;

    this->snapshot_previous();
}

void Scene::snapshot_previous() {
    for (Entity &entity : this->entities_) {
        entity.previous_translation = entity.translation;
    }
}

void Scene::interpolate(float alpha) {
    if (alpha <= 0.0f) {
        return;
    }
    for (Entity &entity : this->entities_) {
        glm::vec3 current = entity.translation;
        entity.translation =
            glm::mix(entity.previous_translation, current, alpha);
        // Restore the exact simulated position afterwards: the blend is a
        // draw-time effect only, and the next update snapshots from
        // `translation`, so leaving it blended would corrupt the
        // simulation state.
        entity.translation = current;
    }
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