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

// The physics layer's implementation: one integration + resolution step
// and the sphere overlap test. Pure logic — no GL, no Engine knowledge
// (see physics.hh for the contract).

#include "physics.hh"

#include <algorithm> // std::clamp
#include <glm/geometric.hpp> // glm::dot

void physics_step(Entity &entity, const PhysicsWorld &world,
                  const glm::vec3 &move, bool jump, float jump_speed,
                  float dt) {
    Body &body = entity.body;

    // Integrate. The horizontal move is applied as-is (the caller scaled
    // it); a jump sets the upward velocity only from the ground (the
    // grounded flag is what stops mid-air jumps); gravity then
    // accelerates the vertical velocity, and the velocity moves the
    // position.
    entity.translation += move;
    if (jump && body.grounded) {
        body.velocity.y = jump_speed;
    }
    body.velocity.y += world.gravity * dt;
    entity.translation += body.velocity * dt;

    // Resolve. The ground clamp zeroes the downward velocity on landing
    // (otherwise it would keep accumulating and every later jump would
    // be spent cancelling it); the wall clamp is a position clamp with no
    // velocity change — the simplest correct boundary, the same policy
    // the game's old clamp used.
    if (entity.translation.y <= world.ground_y) {
        entity.translation.y = world.ground_y;
        body.velocity.y = 0.0f;
        body.grounded = true;
    } else {
        body.grounded = false;
    }
    entity.translation.x = std::clamp(entity.translation.x, -world.bound,
                                      world.bound);
    entity.translation.z = std::clamp(entity.translation.z, -world.bound,
                                      world.bound);
}

bool entities_overlap(const Entity &a, float radius_a, const Entity &b,
                      float radius_b) {
    // Centre distance against the summed radii. The squared comparison
    // avoids the square root; at this scale the difference is academic,
    // but it is the pattern every physics tutorial uses, so it stays.
    float sum = radius_a + radius_b;
    glm::vec3 offset = a.translation - b.translation;
    return glm::dot(offset, offset) <= sum * sum;
}