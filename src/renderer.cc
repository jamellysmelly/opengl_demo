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

// Renderer's implementation: GL resource creation/destruction and the draw
// call. See renderer.hh for the contract.

#include "renderer.hh"

#include "shaders.hh"

void Renderer::init() {
    // Default GL state: depth testing on, so the nearer cube faces are
    // drawn over the farther ones.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // Generate the vertex array and buffer objects used for the polygons.
    // Both the returned ids and the driver's error state are checked, and
    // either failure throws: treating a broken driver as fatal keeps it
    // from silently drawing nothing, and throwing (rather than just
    // logging) matches every other fatal condition here — and clears the
    // latched GL error at this call site instead of letting a later,
    // unrelated log_gl_error() report it at the wrong place. The calls just
    // above (glEnable/glDepthFunc) cannot produce errors on a valid
    // context, so any error here belongs to the glGen calls.
    glGenVertexArrays(1, &this->vao_);
    glGenBuffers(1, &this->vbo_);
    uint32_t gen_error = glGetError();
    if (this->vao_ == 0 || this->vbo_ == 0 || gen_error != GL_NO_ERROR) {
        throw std::runtime_error(
            "glGenVertexArrays/glGenBuffers failed (driver returned id " +
            std::to_string(this->vao_) + "/" + std::to_string(this->vbo_) +
            ", GL error " + std::to_string(gen_error) + ")");
    }

    // Compile and link the shader programs, then default to the
    // vertex-colour one.
    this->vertex_colour_shader =
        ShaderProgram("vertex_colour", vertex_colour_vertex_shader_source,
                      vertex_colour_fragment_shader_source);
    this->solid_colour_shader =
        ShaderProgram("solid_colour", solid_colour_vertex_shader_source,
                      solid_colour_fragment_shader_source);
    this->current_shader = &this->vertex_colour_shader;
}

Renderer::~Renderer() {
    // The shader programs delete their GL programs in their own destructors
    // (which run after this body, while the context is still alive).
    if (this->vao_ != 0) {
        glDeleteVertexArrays(1, &this->vao_);
        this->vao_ = 0;
    }
    if (this->vbo_ != 0) {
        glDeleteBuffers(1, &this->vbo_);
        this->vbo_ = 0;
    }
}

void Renderer::begin_frame(const glm::vec4 &background_colour) {
    glClearColor(background_colour.x, background_colour.y, background_colour.z,
                 background_colour.w);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::draw(const MeshData &mesh, const glm::mat4 &mvp,
                    const glm::vec4 &solid_colour) {
    // Check the shader *before* touching any GL state: the pointer is a raw
    // pointer that could in principle be null, and an unloaded program
    // (id 0) would make glUseProgram a silent no-op. Binding/uploading the
    // VBO first and checking after would mutate GL state on a context that
    // may not be usable.
    if (this->current_shader == nullptr || !this->current_shader->loaded()) {
        throw std::runtime_error("Renderer::draw: no current shader program");
    }

    // Bind the VAO, then the VBO.
    glBindVertexArray(this->vao_);
    glBindBuffer(GL_ARRAY_BUFFER, this->vbo_);

    // Upload the mesh's vertices, but only when the mesh changed since the
    // last upload. The data is static per polygon type (GL's STATIC_DRAW
    // hint says exactly that), so re-uploading every frame with glBufferData
    // would reallocate the buffer store for nothing. The attribute pointers
    // are part of the VAO state, so they only need setting alongside the
    // upload.
    // (24 bytes per vertex: 6 floats x 4 bytes = position + colour.)
    const int polygon_id = mesh.polygon_id;
    if (this->uploaded_polygon_ != polygon_id) {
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

        this->uploaded_polygon_ = polygon_id;
    }

    // Use the current shader program (already validated above) and upload
    // the MVP and the mesh's own uniforms.
    glUseProgram(this->current_shader->id());
    glUniformMatrix4fv(ShaderProgram::static_uniform_location(
                           this->current_shader->id(), "MVP"),
                       1, GL_FALSE, glm::value_ptr(mvp));
    if (this->current_shader == &this->solid_colour_shader) {
        int32_t colour_index =
            this->solid_colour_shader.uniform_location("solid_colour");
        glUniform3f(colour_index, solid_colour.x, solid_colour.y,
                    solid_colour.z);
    }

    // Draw all the mesh's vertices as triangles (no indices: the data is
    // already per-triangle).
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.vertex_count));

    ShaderProgram::log_gl_error("renderer draw");

    // Unbind for future use.
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}