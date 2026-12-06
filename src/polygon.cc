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

const MeshData &mesh_data_for(PolygonType type) {
    switch (type) {
    case PolygonType::Triangle:
        return mesh_data_triangle;
    case PolygonType::Square:
        return mesh_data_square;
    case PolygonType::Cube:
        return mesh_data_cube;
    }
    // Unreachable while PolygonType has exactly these three values; the
    // throw (rather than a silent fallback to one of the meshes) means a
    // future fourth enum value cannot hide behind a wrong-but-plausible
    // default.
    throw std::runtime_error("mesh_data_for: unknown PolygonType value");
}