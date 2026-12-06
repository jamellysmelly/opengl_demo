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

// The mesh table: the static vertex data for each supported polygon type,
// the current selection, and the solid colour. The GL objects that draw it
// (VAO/VBO) and the draw call itself live in Renderer; Polygon is pure data
// + selection, with no GL or Engine knowledge.

// The supported polygon types.
enum class PolygonType { Triangle = 0, Square = 1, Cube = 2 };

// The scene's material: what the textured shader multiplies its sampled
// texture by. One material for the whole demo scene (Phase 2 keeps it flat;
// per-mesh materials arrive with Phase 3's entity list). The base colour
// is edited from the GUI's Colour window; the texture is the Renderer's
// sample texture (procedural — see texture.hh).
struct Material {
    glm::vec3 base_colour = glm::vec3(1.00f, 1.00f, 1.00f);
};

// All vertices are interleaved as 3 position floats + 3 normal floats +
// 3 colour floats + 2 UV floats (stride of 44 bytes; position offset 0,
// normal offset 12, colour offset 24, UV offset 36). The normal feeds the
// lit shader and the UV the textured shader; the other shaders ignore the
// extra attributes (an unused attribute is harmless).
struct MeshData {
    const float *vertices = nullptr;
    uint32_t vertex_count = 0;
    // Which PolygonType this mesh belongs to. The Renderer's upload cache
    // keys on it (meshes are only re-uploaded when it changes), so a mesh
    // that is not one of the known types cannot collide with a cached one.
    int polygon_id = -1;
};

class Polygon {
  public:
    // Interleaved (position, normal, colour, UV) triangle data. The tables
    // below are hand-aligned into readable columns; keep them that way.
    static constexpr float triangle_vertices[33] = {
        // one CCW triangle in the z=0 plane
          0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  1.0f,  1.0f,
         -0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  0.0f,  1.0f,
         -0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  0.0f,  0.0f,
    };

    // The square as two triangles.
    static constexpr float square_vertices[66] = {
        // top-right, top-left, bottom-left
          0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  1.0f,  1.0f,
         -0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  0.0f,  1.0f,
         -0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  0.0f,  0.0f,
        // top-right, bottom-left, bottom-right
          0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  1.0f,  1.0f,
         -0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  0.0f,  0.0f,
          0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  0.0f,
    };

    // The cube as 12 triangles (2 per face; position, normal, colour, UV
    // per vertex). Every vertex of a face carries that face's normal (flat
    // shading: no smooth normals, which keeps the lighting readable on a
    // cube) and its own 0..1 UV square.
    static constexpr float cube_vertices[396] = {
        // front (+z)
         -0.5f,  -0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
          0.5f,  -0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
          0.5f,   0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
        // front (+z)
         -0.5f,  -0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
          0.5f,   0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
         -0.5f,   0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  1.0f,  0.0f,  1.0f,
        // back (-z)
          0.5f,  -0.5f,  -0.5f,   0.0f,   0.0f,  -1.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
         -0.5f,  -0.5f,  -0.5f,   0.0f,   0.0f,  -1.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
         -0.5f,   0.5f,  -0.5f,   0.0f,   0.0f,  -1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
        // back (-z)
          0.5f,  -0.5f,  -0.5f,   0.0f,   0.0f,  -1.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
         -0.5f,   0.5f,  -0.5f,   0.0f,   0.0f,  -1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
          0.5f,   0.5f,  -0.5f,   0.0f,   0.0f,  -1.0f,  1.0f,  0.0f,  1.0f,  0.0f,  1.0f,
        // right (+x)
          0.5f,  -0.5f,   0.5f,   1.0f,   0.0f,   0.0f,  1.0f,  1.0f,  0.0f,  0.0f,  0.0f,
          0.5f,  -0.5f,  -0.5f,   1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
          0.5f,   0.5f,  -0.5f,   1.0f,   0.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
        // right (+x)
          0.5f,  -0.5f,   0.5f,   1.0f,   0.0f,   0.0f,  1.0f,  1.0f,  0.0f,  0.0f,  0.0f,
          0.5f,   0.5f,  -0.5f,   1.0f,   0.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
          0.5f,   0.5f,   0.5f,   1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  1.0f,  0.0f,  1.0f,
        // left (-x)
         -0.5f,  -0.5f,  -0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
         -0.5f,  -0.5f,   0.5f,  -1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
         -0.5f,   0.5f,   0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  1.0f,  1.0f,  1.0f,
        // left (-x)
         -0.5f,  -0.5f,  -0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
         -0.5f,   0.5f,   0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  1.0f,  1.0f,  1.0f,
         -0.5f,   0.5f,  -0.5f,  -1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  1.0f,  0.0f,  1.0f,
        // top (+y)
         -0.5f,   0.5f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
          0.5f,   0.5f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f,
          0.5f,   0.5f,  -0.5f,   0.0f,   1.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
        // top (+y)
         -0.5f,   0.5f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
          0.5f,   0.5f,  -0.5f,   0.0f,   1.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
         -0.5f,   0.5f,  -0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  0.0f,  1.0f,  0.0f,  1.0f,
        // bottom (-y)
         -0.5f,  -0.5f,  -0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
          0.5f,  -0.5f,  -0.5f,   0.0f,  -1.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
          0.5f,  -0.5f,   0.5f,   0.0f,  -1.0f,   0.0f,  0.0f,  1.0f,  1.0f,  1.0f,  1.0f,
        // bottom (-y)
         -0.5f,  -0.5f,  -0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
          0.5f,  -0.5f,   0.5f,   0.0f,  -1.0f,   0.0f,  0.0f,  1.0f,  1.0f,  1.0f,  1.0f,
         -0.5f,  -0.5f,   0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  0.0f,  1.0f,  0.0f,  1.0f,
    };

    // Returns the mesh data for the current polygon type.
    const MeshData &current_mesh() const;

    // The current solid colour, in 0..1 sRGB floats.
    glm::vec4 solid_colour = glm::vec4(1.00f, 0.00f, 0.00f, 1.00f);

    // The scene's material (the textured shader's base colour; see the
    // Material comment above).
    Material material{};

    PolygonType current_polygon = PolygonType::Cube;

    // Sets the solid colour to a random value.
    void rand_colour();

  private:
    // Returns a random float in 0..1.
    float random_float();

    std::mt19937 rng_{std::random_device{}()};
};