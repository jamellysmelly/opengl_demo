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

// The mesh table's implementation: the static vertex data, the per-type
// mesh data, and the lookup. Pure data, no GL (the draw call lives in
// Renderer). See polygon.hh for the contract.

#include "polygon.hh"

namespace {

// Interleaved (position, normal, colour, UV) triangle data. The tables are
// hand-aligned into readable columns; keep them that way. Winding is CCW
// and normals are unit length (verified when the tables were written — if
// they are ever edited, re-verify winding or the lighting breaks
// silently).

// One CCW triangle in the z=0 plane.
constexpr float triangle_vertices[33] = {
      0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  1.0f,  1.0f,
     -0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  0.0f,  1.0f,
     -0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  0.0f,  0.0f,
};

// The square as two triangles.
constexpr float square_vertices[66] = {
    // top-right, top-left, bottom-left
      0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  1.0f,  1.0f,
     -0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  0.0f,  1.0f,
     -0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  0.0f,  0.0f,
    // top-right, bottom-left, bottom-right
      0.5f,   0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  1.0f,  1.0f,
     -0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
      0.5f,  -0.5f,   0.0f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  0.0f,
};

// The ground plane as two triangles in the XZ plane, vertices running
// counter-clockwise seen from above (+Y) so the cross product of two edges
// points along the declared +Y normal (the same CCW rule the square and
// cube tables follow — verified by the edge cross product, since a wrong
// winding here would light the floor from below).
//
// This is the arena *floor* quad, not a generic plane: its UVs span
// 0..plane_uv_repeats (not 0..1) so the grid texture — one tile per UV
// unit, REPEAT-wrapped — lays down one grid cell per world unit across the
// floor. The floor entity scales the unit quad (positions ±0.5) up to the
// arena size; scale affects positions, not these UVs, so the cell count is
// fixed here. See Scene::build_game_level() for the floor entity.
//
// The vertex colours are white: every mode is texture-aware now, and the
// floor's identity is its grid texture — white lets the texture (and the
// entity's solid_colour / base_colour tints) show through unmodified
// instead of painting a gradient over it.
constexpr int plane_uv_repeats = 8; // one grid cell per world unit
constexpr float plane_vertices[66] = {
    // north-west, south-east, north-east
     -0.5f,   0.0f,  -0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,
      0.5f,   0.0f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  1.0f,  8.0f,  8.0f,
      0.5f,   0.0f,  -0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  1.0f,  8.0f,  0.0f,
    // north-west, south-west, south-east
     -0.5f,   0.0f,  -0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,
     -0.5f,   0.0f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  8.0f,
      0.5f,   0.0f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  1.0f,  8.0f,  8.0f,
};

// The cube as 12 triangles (2 per face; position, normal, colour, UV per
// vertex). Every vertex of a face carries that face's normal (flat shading:
// no smooth normals, which keeps the lighting readable on a cube) and its
// own 0..1 UV square.
constexpr float cube_vertices[396] = {
    // front (+z)
     -0.5f,  -0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
      0.5f,  -0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
      0.5f,   0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
    // front (+z)
     -0.5f,  -0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
      0.5f,   0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
     -0.5f,   0.5f,   0.5f,   0.0f,   0.0f,   1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  1.0f,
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
      0.5f,   0.5f,  -0.5f,   1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
      0.5f,   0.5f,   0.5f,   1.0f,   0.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
    // left (-x)
     -0.5f,  -0.5f,  -0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     -0.5f,  -0.5f,   0.5f,  -1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
     -0.5f,   0.5f,   0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  1.0f,  1.0f,  1.0f,
    // left (-x)
     -0.5f,  -0.5f,  -0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
     -0.5f,   0.5f,   0.5f,  -1.0f,   0.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  1.0f,
     -0.5f,   0.5f,  -0.5f,  -1.0f,   0.0f,   0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  1.0f,
    // top (+y)
     -0.5f,   0.5f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
      0.5f,   0.5f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f,
      0.5f,   0.5f,  -0.5f,   0.0f,   1.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
    // top (+y)
     -0.5f,   0.5f,   0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
      0.5f,   0.5f,  -0.5f,   0.0f,   1.0f,   0.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f,
     -0.5f,   0.5f,  -0.5f,   0.0f,   1.0f,   0.0f,  0.0f,  0.0f,  1.0f,  1.0f,  1.0f,
    // bottom (-y)
     -0.5f,  -0.5f,  -0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
      0.5f,  -0.5f,  -0.5f,   0.0f,  -1.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.0f,
      0.5f,  -0.5f,   0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  1.0f,  0.0f,  1.0f,  1.0f,
    // bottom (-y)
     -0.5f,  -0.5f,  -0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  0.0f,  0.0f,  0.0f,  0.0f,
      0.5f,  -0.5f,   0.5f,   0.0f,  -1.0f,   0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  1.0f,
      0.5f,  -0.5f,   0.5f,   0.0f,  -1.0f,   0.0f,  1.0f,  1.0f,  0.0f,  1.0f,  1.0f,
};

} // namespace

// The mesh data for each supported polygon: a pointer into the static
// vertex table and the number of vertices to draw. (The counts match the
// tables: the cube is 12 triangles x 3 vertices.) These are the objects
// the Scene's entities point at.
const MeshData mesh_data_triangle{triangle_vertices, 3,
                                  static_cast<int>(PolygonType::Triangle)};
const MeshData mesh_data_square{square_vertices, 6,
                                static_cast<int>(PolygonType::Square)};
const MeshData mesh_data_cube{cube_vertices, 36,
                              static_cast<int>(PolygonType::Cube)};
const MeshData mesh_data_plane{plane_vertices, 6,
                               static_cast<int>(PolygonType::Plane)};

const MeshData &mesh_data_for(PolygonType type) {
    switch (type) {
    case PolygonType::Triangle:
        return mesh_data_triangle;
    case PolygonType::Square:
        return mesh_data_square;
    case PolygonType::Cube:
        return mesh_data_cube;
    case PolygonType::Plane:
        return mesh_data_plane;
    }
    // Unreachable while PolygonType has exactly these four values; the
    // throw (rather than a silent fallback to one of the meshes) means a
    // future fifth enum value cannot hide behind a wrong-but-plausible
    // default.
    throw std::runtime_error("mesh_data_for: unknown PolygonType value");
}