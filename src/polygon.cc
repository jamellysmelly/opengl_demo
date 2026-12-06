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

// Polygon's implementation: the mesh table lookup and the random colour.
// The static vertex tables and the class contract are in polygon.hh; the GL
// draw call lives in Renderer (the layering split is described in
// ROADMAP.md).

#include "polygon.hh"

namespace {

// The mesh data for each supported polygon: a pointer into the static
// vertex table and the number of vertices to draw. (The counts match the
// tables: the cube is 12 triangles x 3 vertices.)
const MeshData mesh_data_triangle{Polygon::triangle_vertices, 3,
                                  static_cast<int>(PolygonType::Triangle)};
const MeshData mesh_data_square{Polygon::square_vertices, 6,
                                static_cast<int>(PolygonType::Square)};
const MeshData mesh_data_cube{Polygon::cube_vertices, 36,
                              static_cast<int>(PolygonType::Cube)};

} // namespace

const MeshData &Polygon::current_mesh() const {
    switch (this->current_polygon) {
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
    throw std::runtime_error("current_mesh: unknown PolygonType value");
}

// Sets the solid colour to a random value.
void Polygon::rand_colour() {
    this->solid_colour.x = this->random_float();
    this->solid_colour.y = this->random_float();
    this->solid_colour.z = this->random_float();
    this->solid_colour.w = 1.00f;
}

float Polygon::random_float() {
    std::uniform_real_distribution<float> distribution(0.0f, 1.0f);
    return distribution(this->rng_);
}