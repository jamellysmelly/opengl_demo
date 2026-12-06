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

#include "audio.hh"
#include "entity.hh"
#include "input.hh"

// The proving game (Phase 4): the smallest thing that exercises the whole
// engine — input, fixed-timestep update, scene mutation, rendering — in
// one minimal package. The player cube (scene entity 0, by the convention
// Scene::build_game_level() establishes) is driven by the named input
// actions; walking near a collectible (scene entity 1..count) removes it
// and increments the counter; collecting them all wins; R restarts.
//
// Pure logic: it reads the Scene and the Input and mutates the Scene —
// no GL, no SDL events, no Engine knowledge. The Engine calls update()
// once per fixed timestep with the Input already sampled. Pickup is a
// plain XZ-distance check, not an AABB/physics system (that is a Phase 6
// candidate; a sphere test is all this game needs and keeps the game
// explainable in one screen).

class Game {
  public:
    // The player's movement speed in world units per second (the fixed
    // timestep scales it). Fast enough to cross the level in a few
    // seconds; slow enough to steer.
    static constexpr float player_speed = 4.0f;

    // The pickup distance: the player collects a collectible when its
    // centre comes within this many world units (XZ plane — the game is
    // flat, both sit at y = 0). Roughly the sum of the two radii (the
    // player cube is ~0.5, the collectible square ~0.2).
    static constexpr float pickup_distance = 0.7f;

    // The arena bound: the player cannot leave the box |x|,|z| <= arena.
    // Clamped, not bounced — the simplest correct boundary.
    static constexpr float arena_bound = 4.0f;

    // Number of collectibles in the game level (must match
    // Scene::build_game_level()).
    static constexpr int collectible_count = 6;

    // (Re)starts the game against the given scene: rebuilds the game
    // level, resets the counter and state. The Engine calls this at
    // startup (the default scene); R calls it mid-run.
    void start(Scene &scene);

    // One fixed update step: reads the input (movement, restart), moves
    // the player, checks for pickups, and updates the win state. `dt` is
    // the fixed timestep in seconds. The scene's previous-translation
    // snapshot is taken here (start of the step), so the render can blend
    // towards the post-update positions. Collected collectibles are
    // *removed* from the scene (Scene::remove), so the entity indices
    // shift — the Game tracks the player by the convention that it is
    // always entity 0 and never removes it. Sounds are played through the
    // given Audio (pickup per collectible, win on the last one); the
    // Audio is a parameter, not a member, keeping the Game pure logic
    // (same shape as the Scene and Input parameters).
    void update(Scene &scene, const Input &input, Audio &audio, float dt);

    // The collectibles collected so far (the GUI's readout).
    int collected() const { return this->collected_; }

    // True once every collectible is collected (the win state; movement
    // stops and the GUI says so).
    bool won() const { return this->collected_ == collectible_count; }

  private:
    // The collectibles collected so far.
    int collected_ = 0;

    // True once the win arpeggio has played (so it fires on the
    // transition into the win state, not every step while won). Reset by
    // start().
    bool win_played_ = false;
};