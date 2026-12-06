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

#include <glm/gtc/matrix_transform.hpp> // glm::mix

#include "polygon.hh"
#include "texture.hh" // TextureKind (the material's texture choice)

// The scene layer (Phase 3): a flat list of entities — one transform,
// one mesh, one material each. There is deliberately no scene graph:
// parent-transform math is the top readability killer in toy engines,
// and a flat list keeps every entity's world transform explicit and
// trivially editable from the GUI. Pure data, like the mesh table in
// polygon.hh: no GL, no Engine knowledge — the Renderer draws what a
// Scene contains.

// The scene's material: the entity's texture and the textured shader's
// base colour. Each entity carries its own, so entities can differ without
// touching the Renderer. The texture is sampled by *every* shader mode (all
// modes are texture-aware); the base_colour is the textured shader's colour
// source. The texture is one of the Renderer's procedural textures
// (Checkerboard or Grid — see texture.hh), picked per entity.
struct Material {
    glm::vec3 base_colour = glm::vec3(1.00f, 1.00f, 1.00f);
    TextureKind texture = TextureKind::Checkerboard;
};

// A physics body: an entity's velocity, kept here (in the scene layer)
// because it is per-entity simulation state that the physics step
// (physics.hh) reads and writes. Entities carry one by value — no
// ownership question, no lifetime to manage. Pure data: no GL, no Engine
// knowledge.
struct Body {
    glm::vec3 velocity = glm::vec3(0.0f);

    // True while the body rests on the ground (set by the physics step,
    // consumed by the game's jump logic — a jump is only allowed from
    // the ground).
    bool grounded = false;

    // True when this entity moves under physics control (the player in
    // the proving game). Static entities (the collectibles) leave it
    // false and are never stepped.
    bool dynamic = false;
};

// One drawable object: a mesh to draw and where to put it. The mesh is a
// pointer into the static tables in polygon.cc (they are shared, immutable
// vertex data — the entity never owns or modifies one); the material is
// the entity's own copy.
struct Entity {
    // The mesh this entity draws. Valid for the program's lifetime (the
    // tables are static); the Scene never re-points it at temporary data.
    const MeshData *mesh = nullptr;

    // Where the entity sits in the scene: translation, then rotation about
    // the Y axis, then scale (the usual compose order — the transform is
    // applied to the vertex right-to-left, so the scale happens first).
    glm::vec3 translation = glm::vec3(0.0f);
    float rotation_y = 0.0f;
    float scale = 1.0f;

    // The translation at the *previous* fixed update, for the render's
    // interpolation between simulated states (Engine::advance_simulation()
    // runs updates at a fixed 60 Hz while frames happen at any rate; the
    // render blends previous -> current by the accumulator's fraction).
    // Only the translation is interpolated: rotation and scale change in
    // whole steps in this toy engine, and a snapped spin is invisible at
    // this scale. The Scene::interpolate() pass keeps the two in sync.
    glm::vec3 previous_translation = glm::vec3(0.0f);

    // The entity's material (its texture and the textured shader's base
    // colour).
    Material material{};

    // The entity's solid colour (the solid-colour shader's uniform), in
    // 0..1 sRGB floats. Per-entity so the GUI can colour individual
    // objects; the vertex- and lit-shaders ignore it (they take their
    // colours from the mesh).
    glm::vec4 solid_colour = glm::vec4(1.00f, 0.00f, 0.00f, 1.00f);

    // The entity's world transform (translation * rotation * scale),
    // computed on demand. The Renderer multiplies it by the camera's
    // projection to get the per-entity MVP.
    glm::mat4 transform() const;

    // The entity's physics body (see Body). Every entity carries one;
    // only the moving ones set dynamic = true and get stepped (the
    // collectibles sit at rest and are never touched by the physics
    // step).
    Body body{};
};

// The scene: a flat list of entities and the hardcoded level that fills
// it. The Engine owns one; the Renderer draws its entities and the GUI
// edits them (the selected one, for now).
class Scene {
  public:
    // Adds an entity and returns its index. The Scene owns the entity
    // (the list is the owner); the pointer it stores is stable only until
    // the next add/reserve — the GUI re-fetches by index, not by pointer.
    size_t add(const Entity &entity);

    // The entity count (the selftest checks it; the GUI iterates with it).
    size_t size() const { return this->entities_.size(); }

    // The entity at `index`. Throws std::out_of_range on a bad index
    // (the GUI only iterates size(), and the selftest checks known ones).
    const Entity &get(size_t index) const;
    Entity &get(size_t index);

    // The index of the entity the GUI edits (the "selected" entity), or
    // -1 when nothing is selected. Kept as a plain int so an unset state
    // is representable without <optional>.
    int selected = 0;

    // Replaces the scene with the hardcoded demo level (see the .cc for
    // the layout). The Engine calls this for the demo/selftest scene.
    void build_demo_level();

    // Replaces the scene with the proving game's level: the player cube
    // (entity 0, the Game's convention) plus a ring of collectibles. The
    // Engine builds this at startup as the default scene; the Game (see
    // game.hh) simulates it.
    void build_game_level();

    // Removes the entity at `index` (the Game parks collected
    // collectibles this way; the GUI's selection is clamped so it never
    // dangles). Throws std::out_of_range on a bad index.
    void remove(size_t index);

    // Snapshots every entity's current translation as its previous
    // translation — call at the start of each fixed update, so the
    // interpolation always blends the two most recent simulated states.
    void snapshot_previous();

    // Blends every entity's translation between previous and current by
    // `alpha` (0..1) — call once per render, after the fixed updates and
    // before drawing. The *current* translations are restored afterwards
    // (the blend is a draw-time effect; the simulation's state must stay
    // exact). alpha <= 0 leaves entities at their simulated positions.
    void interpolate(float alpha);

    // Returns a random float in 0..1 (the GUI's "random colour" button).
    static float random_float();

  private:
    std::vector<Entity> entities_{};
};