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

#include "entity.hh"

// The toy physics layer: gravity, a ground plane, and box-bounded walls,
// all in world space. It is deliberately the smallest useful physics
// system — one velocity per entity, one ground, no collisions between
// bodies — the "AABB + gravity" candidate from the roadmap. Pure logic:
// it reads and writes entity positions and the Body state and knows
// nothing about GL, SDL, or the Engine.

// The world constants a physics step needs. They are plain data, not
// globals: a step takes them as a parameter, so the selftest can drive a
// step with different numbers and the game's values stay visible where
// the game level is built.
struct PhysicsWorld {
    // Downward acceleration in world units per second squared (the Y
    // axis is up). Negative: gravity pulls towards the ground.
    float gravity = -20.0f;

    // The ground plane's height: an entity's origin cannot go below it.
    float ground_y = 0.0f;

    // Half-extents of the box the arena walls bound (|x|, |z| <= bound).
    float bound = 4.0f;
};

// One fixed physics step for the entity's body: integrate (horizontal
// move + gravity + velocity), then resolve (ground clamp, wall clamp).
//
// `entity` is the moving entity (its translation and body are written);
// `move` is this step's horizontal displacement (the caller normalized
// the input direction and scaled it by speed and dt); `jump` asks for a
// jump, which only fires when the body is grounded (the caller decides
// the jump speed policy — the step just applies `jump_speed` as the
// upward velocity); `dt` is the fixed timestep in seconds.
//
// The step is unconditional: a body with zero velocity and a zero move
// simply stays where it is, so a static entity could be stepped too —
// the game only steps the one that moves.
void physics_step(Entity &entity, const PhysicsWorld &world,
                  const glm::vec3 &move, bool jump, float jump_speed,
                  float dt);

// True when the two entities' spheres (centres, radius each) overlap —
// the game's pickup test. A sphere test, not an AABB one: the
// collectibles are small and symmetric, so the round check is all the
// game needs (and it keeps the pickup independent of the entities'
// scales).
bool entities_overlap(const Entity &a, float radius_a, const Entity &b,
                      float radius_b);