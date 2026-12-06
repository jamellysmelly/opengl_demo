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

// The mesh table: the static vertex data for each supported polygon type
// and the lookup that maps a PolygonType to its mesh. Pure data, no GL:
// the GL objects that draw the data (VAO/VBO) and the draw call live in
// Renderer, and the objects that place meshes in the scene live in
// entity.hh (Phase 3 moved the scene's material and selection there).

// The supported polygon types.
enum class PolygonType { Triangle = 0, Square = 1, Cube = 2, Plane = 3 };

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

// The mesh data for each polygon type (defined in polygon.cc, pointing at
// the static vertex tables in polygon.hh). The Scene's entities hold
// pointers to these; they are shared, immutable vertex data.
extern const MeshData mesh_data_triangle;
extern const MeshData mesh_data_square;
extern const MeshData mesh_data_cube;
extern const MeshData mesh_data_plane;

// The mesh data for a polygon type. Throws std::runtime_error on an
// unknown enum value (a future fourth value cannot hide behind a
// wrong-but-plausible default).
const MeshData &mesh_data_for(PolygonType type);

// The supported rotation axes. glm::rotate() expects a *normalized* axis,
// so these are unit vectors. The Camera and the entity transforms share
// them; they live here (scene-level geometry) rather than in camera.hh so
// the scene layer does not depend on the camera.
namespace CameraAxis {
inline constexpr glm::vec3 X{1.0f, 0.0f, 0.0f};
inline constexpr glm::vec3 Y{0.0f, 1.0f, 0.0f};
inline constexpr glm::vec3 Z{0.0f, 0.0f, 1.0f};
} // namespace CameraAxis