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

// Polygon's implementation: the static mesh table and the GL draw call.
// Everything else (state, VAO/VBO, which polygon is current) is declared in
// polygon.hh.

#include "engine.hh"

namespace {

// The mesh data for each supported polygon: a pointer into the static
// vertex table, the number of vertices to draw, and a display name.
// (The counts match the tables: the cube is 12 triangles x 3 vertices.)
const MeshData mesh_data_triangle{Polygon::triangle_vertices, 3, "Triangle"};
const MeshData mesh_data_square{Polygon::square_vertices, 6, "Square"};
const MeshData mesh_data_cube{Polygon::cube_vertices, 36, "Cube"};

} // namespace

const MeshData &Polygon::current_mesh() const {
    switch (this->current_polygon) {
    case PolygonType::Triangle:
        return mesh_data_triangle;
    case PolygonType::Square:
        return mesh_data_square;
    case PolygonType::Cube:
    default:
        return mesh_data_cube;
    }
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

// Binds the current mesh's data, sets up the vertex attributes, and draws
// it with the engine's current shader program.
void Polygon::present_current_polygon(Engine *engine) {
    // The mesh to draw this frame, looked up from the current polygon type.
    const MeshData &mesh = this->current_mesh();

    // Bind the VAO, then the VBO.
    glBindVertexArray(engine->vao);
    glBindBuffer(GL_ARRAY_BUFFER, engine->vbo);

    // Upload the current polygon's vertices. GL_STATIC_DRAW because the
    // data never changes for a given polygon type (24 bytes per vertex:
    // 6 floats x 4 bytes = position + colour).
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh.vertex_count * 24),
                 mesh.vertices, GL_STATIC_DRAW);

    // Attribute 0: position (3 floats), stride 24, offset 0.
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          (void *)0);
    glEnableVertexAttribArray(0);
    // Attribute 1: colour (3 floats), stride 24, offset 12.
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // Use the current shader program and upload its uniforms.
    glUseProgram(engine->current_shader->id());
    if (engine->current_shader == &engine->solid_colour_shader) {
        int32_t colour_index =
            engine->current_shader->uniform_location("solid_colour");
        glUniform3f(colour_index, this->solid_colour.x, this->solid_colour.y,
                    this->solid_colour.z);
    }

    // Draw all the mesh's vertices as triangles (no indices: the data is
    // already per-triangle).
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.vertex_count));

    ShaderProgram::log_gl_error("polygon draw");

    // Unbind for future use.
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}
