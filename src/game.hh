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
#include "physics.hh"

// The proving game (Phase 4): the smallest thing that exercises the whole
// engine — input, fixed-timestep update, scene mutation, rendering — in
// one minimal package. The player cube (scene entity 0, by the convention
// Scene::build_game_level() establishes) is driven by the named input
// actions; walking near a collectible (scene entity 1..count) removes it
// and increments the counter; collecting them all wins; R restarts.
//
// The player's motion is the toy physics layer's job (physics.hh): the
// game decides *what* the input means (a horizontal move, a jump) and the
// physics step decides where the entity ends up (gravity, ground, walls).
//
// Pure logic: it reads the Scene and the Input and mutates the Scene —
// no GL, no SDL events, no Engine knowledge. The Engine calls update()
// once per fixed timestep with the Input already sampled.

class Game {
  public:
    // The player's horizontal speed in world units per second (the fixed
    // timestep scales it). Fast enough to cross the level in a few
    // seconds; slow enough to steer.
    static constexpr float player_speed = 4.0f;

    // The upward velocity a jump sets (world units per second). With the
    // world's gravity this gives a roughly one-unit-high hop — enough to
    // feel like a jump, small enough to stay readable.
    static constexpr float jump_speed = 7.0f;

    // The player's pickup sphere radius (the collectible's is half its
    // size, ~0.2): the sum is the old flat pickup distance, so the pickup
    // feel is unchanged.
    static constexpr float pickup_radius = 0.5f;

    // The collectibles' spin speed about their Y axis, in radians per
    // second (the fixed timestep scales it). A slow, steady turn so each
    // cube catches the light from every angle as the camera orbits — the
    // point of spinning them is that they never go edge-on and disappear
    // (see Scene::build_game_level()).
    static constexpr float collectible_spin_speed = 1.5f;

    // Number of collectibles in the game level (must match
    // Scene::build_game_level()).
    static constexpr int collectible_count = 6;

    // The index of the first collectible in the scene. The level's
    // conventions (Scene::build_game_level): entity 0 is the player,
    // entity 1 is the arena floor (never a collectible), so the
    // collectibles start at 2. The Game's spin and pickup loops begin here
    // to skip the player and the floor; both are at fixed indices and never
    // removed, so the collectible indices below them stay stable.
    static constexpr size_t first_collectible_index = 2;

    // (Re)starts the game against the given scene: rebuilds the game
    // level, resets the counter, state, and the player's physics body.
    // The Engine calls this at startup (the default scene); R calls it
    // mid-run.
    void start(Scene &scene);

    // One fixed update step: reads the input (movement, jump, restart),
    // steps the player's physics, checks for pickups, and updates the win
    // state. `dt` is the fixed timestep in seconds. `camera_yaw` is the
    // camera's view yaw (radians): the movement actions are interpreted
    // relative to it, so "forward" is always where the camera looks rather
    // than a fixed scene axis (the Engine passes it in each frame; the Game
    // stays pure logic and never learns what a Camera is). The scene's
    // previous-translation snapshot is taken here (start of the step), so
    // the render can blend towards the post-update positions. Collected
    // collectibles are *removed* from the scene (Scene::remove), so the
    // entity indices shift — the Game tracks the player by the convention
    // that it is always entity 0 and never removes it. Sounds are played
    // through the given Audio (pickup per collectible, win on the last
    // one); the Audio is a parameter, not a member, keeping the Game pure
    // logic (same shape as the Scene and Input parameters).
    void update(Scene &scene, const Input &input, Audio &audio, float dt,
                float camera_yaw);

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

    // The physics world constants (see physics.hh). Defaults match the
    // arena the game level is built in.
    PhysicsWorld world_{};
};
