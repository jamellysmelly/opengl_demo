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

// The proving game's implementation: the fixed update. Pure logic — no GL,
// no SDL events (see game.hh for the contract).

#include "game.hh"

void Game::start(Scene &scene) {
    scene.build_game_level();
    this->collected_ = 0;
    this->win_played_ = false;

    // The player's physics body is rebuilt with the level: the player
    // starts on the ground, at rest, and dynamic (the collectibles are
    // static and never stepped — see physics.hh).
    Entity &player = scene.get(0);
    player.body = Body{};
    player.body.dynamic = true;
}

void Game::update(Scene &scene, const Input &input, Audio &audio, float dt,
                  float camera_yaw) {
    // The snapshot pairs every entity's current translation as "previous",
    // so the render's interpolation blends the last two simulated states.
    scene.snapshot_previous();

    // R restarts at any time (including after a win — that is the point
    // of the win state: something to restart *from*).
    if (input.down(InputAction::Restart)) {
        this->start(scene);
        return;
    }

    // A won game is over: the player stops, the win message stays up, and
    // only R does anything. (Checked before the physics step so the win
    // frame is the last one that moved.)
    if (this->won()) {
        return;
    }

    // The player (entity 0 — the convention build_game_level()
    // establishes): the input becomes a horizontal move (normalized
    // direction scaled by speed and dt) and a jump request; the physics
    // step decides where the entity actually ends up (gravity, ground,
    // walls — see physics.hh).
    //
    // The move is camera-relative: the input's direction (W = -Z, into the
    // screen — see Input::move_direction) is rotated by the *negative*
    // camera yaw so "forward" is always where the camera looks, not a fixed
    // scene axis. The camera's model-view rotates the world by Ry(yaw)
    // (camera.cc), so the view's horizontal forward is Ry(-yaw) applied to
    // (0,0,-1) — the same convention the first-person facing uses
    // (rotation_y = -yaw), and the walk-into-the-screen check confirms the
    // sign numerically (Ry(-yaw)·W lands on the view's forward, dot 1.0;
    // the opposite sign gives 0.17 at yaw 0.7).
    Entity &player = scene.get(0);
    glm::vec3 direction = input.move_direction();
    if (glm::length(direction) > 0.0f) {
        glm::mat4 yaw_rotation =
            glm::rotate(glm::mat4(1.0f), -camera_yaw,
                        glm::vec3(0.0f, 1.0f, 0.0f));
        direction = glm::vec3(yaw_rotation * glm::vec4(direction, 0.0f));
    }
    glm::vec3 move = direction * player_speed * dt;
    physics_step(player, this->world_, move, input.down(InputAction::Jump),
                 jump_speed, dt);

    // Spin the collectibles about their Y axis so they catch the light from
    // every angle as the camera orbits (a flat quad would go edge-on and
    // vanish — see Scene::build_game_level()). Pure presentation: the spin
    // does not affect the sphere pickup test, which is rotation-independent.
    // Done here, in the simulation, alongside the player's motion; the
    // rotation is deliberately not interpolated (entity.hh), and a 60 Hz
    // spin is smooth without it. Starts at first_collectible_index to skip
    // the player (0) and the floor (1).
    for (size_t i = first_collectible_index; i < scene.size(); ++i) {
        Entity &collectible = scene.get(i);
        collectible.rotation_y += collectible_spin_speed * dt;
    }

    // Pickup: a collectible whose sphere overlaps the player's is
    // collected and *removed* from the scene (erase shifts the tail down,
    // so the scan below re-checks the same index after a removal — the
    // next collectible slid into it). The player (0) and the floor (1) are
    // at fixed indices and never removed, so the scan starts at
    // first_collectible_index and the collectible indices stay stable.
    for (size_t i = first_collectible_index; i < scene.size();
         /* no ++: a removal shifts */) {
        const Entity &collectible = scene.get(i);
        if (entities_overlap(player, pickup_radius, collectible,
                             collectible.scale * 0.5f)) {
            ++this->collected_;
            scene.remove(i);
            // The pickup blip (Phase 5 PoC). Stays inside the removal
            // branch so each collectible plays exactly once.
            audio.play(Sound::Pickup);
            // Stay on this index: the next collectible slid into it.
        } else {
            ++i;
        }
    }

    // The win arpeggio fires on the transition into the win state (the
    // last pickup above just happened), not every step while won — the
    // win gate at the top of update() returns early afterwards, so this
    // is the only place it can play.
    if (this->won() && !this->win_played_) {
        this->win_played_ = true;
        audio.play(Sound::Win);
    }
}