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
// + selection, with no GL or Engine knowledge. See ROADMAP.md.

// The supported polygon types.
enum class PolygonType { Triangle = 0, Square = 1, Cube = 2 };

// All vertices are interleaved as 3 position floats + 3 colour floats
// (stride of 24 bytes, position offset 0, colour offset 12).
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
    // Interleaved (position, colour) triangle data. The tables below are
    // hand-aligned into readable columns; clang-format off keeps its
    // re-alignment/reflow from destroying that (the cube table in particular
    // becomes unreadable when wrapped).
    // clang-format off
    static constexpr float triangle_vertices[18] = {
        // Position         // Colour
        0.5f,  0.5f,  0.0f, 1.0f, 0.0f, 0.0f, // Top right
        -0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f, // Bottom left
        -0.5f, 0.5f,  0.0f, 0.0f, 0.0f, 1.0f, // Top left
    };

    // The square as two triangles.
    static constexpr float square_vertices[36] = {
        // Position         // Colour
        0.5f, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f,   // Top right
        -0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f, // Bottom left
        -0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 1.0f,  // Top left
        0.5f, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f,   // Top right
        -0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f, // Bottom left
        0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 1.0f,  // Bottom right
    };

    // The cube as 12 triangles (2 per face).
    static constexpr float cube_vertices[216] = {
        // Position          // Colour
        -0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f, // Front
        -0.5f, -0.5f, 0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, 0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, 0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, -0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 1.0f, 1.0f, 0.0f,
        0.5f, -0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, 0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
        0.5f, -0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, 0.5f, 0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, 0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, -0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f, 0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        -0.5f, 0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f, 0.5f, 0.0f, 1.0f, 0.0f,
        0.5f, -0.5f, 0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, 0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        0.5f, -0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
        0.5f, 0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
        0.5f, 0.5f, 0.5f, 0.0f, 1.0f, 0.0f,
        0.5f, -0.5f, 0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, 0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        0.5f, 0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, 0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, 0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, 0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
        -0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 1.0f,
        0.5f, 0.5f, 0.5f, 1.0f, 0.0f, 0.0f,
        -0.5f, 0.5f, 0.5f, 0.0f, 1.0f, 0.0f,
        0.5f, -0.5f, 0.5f, 0.0f, 0.0f, 1.0f
    };
    // clang-format on

    // Returns the mesh data for the current polygon type.
    const MeshData &current_mesh() const;

    // The current solid colour, in 0..1 sRGB floats.
    glm::vec4 solid_colour = glm::vec4(1.00f, 0.00f, 0.00f, 1.00f);

    PolygonType current_polygon = PolygonType::Cube;

    // Sets the solid colour to a random value.
    void rand_colour();

  private:
    // Returns a random float in 0..1.
    float random_float();

    std::mt19937 rng_{std::random_device{}()};
};
