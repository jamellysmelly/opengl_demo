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

#include <algorithm> // std::clamp

void Game::start(Scene &scene) {
    scene.build_game_level();
    this->collected_ = 0;
    this->win_played_ = false;
}

void Game::update(Scene &scene, const Input &input, Audio &audio, float dt) {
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
    // only R does anything. (Checked before movement so the win frame is
    // the last one that moved.)
    if (this->won()) {
        return;
    }

    // Move the player (entity 0 — the convention build_game_level()
    // establishes) along the normalized input direction.
    glm::vec3 direction = input.move_direction();
    Entity &player = scene.get(0);
    player.translation += direction * player_speed * dt;

    // Clamp to the arena (a box bound, not a bounce — the simplest correct
    // boundary; see game.hh).
    player.translation.x = std::clamp(player.translation.x, -arena_bound,
                                      arena_bound);
    player.translation.z = std::clamp(player.translation.z, -arena_bound,
                                      arena_bound);

    // Pickup: a collectible within pickup_distance of the player (XZ
    // plane) is collected and *removed* from the scene (erase shifts the
    // tail down, so the scan below re-checks the same index after a
    // removal — the next collectible slid into it). The player is always
    // entity 0 and never removed, so its index is stable.
    const glm::vec3 player_position = player.translation;
    for (size_t i = 1; i < scene.size(); /* no ++: a removal shifts */) {
        const Entity &collectible = scene.get(i);
        glm::vec3 offset = collectible.translation - player_position;
        offset.y = 0.0f; // the game is flat; ignore any y drift
        if (glm::length(offset) <= pickup_distance) {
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