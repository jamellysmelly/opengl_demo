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

// The rendering layer: owns the GL resources (the vertex array / buffer
// objects and the shader programs, compiled from the shaders/ files on
// disk), the per-mesh upload cache, and the draw calls. It knows nothing
// about SDL, the window, the scene, or the GUI — it draws what it is told
// onto whatever context Platform made current.

#pragma once

#include "includes.hh"
#include "polygon.hh"
#include "shader_program.hh"

// Owns the GL render state and the draw calls. init() must run with a live
// GL context (Platform::init() guarantees one); it throws
// std::runtime_error on any failure. The destructor deletes the GL objects
// and must also run with a live context (Engine orders that explicitly).
class Renderer {
  public:
    // The shader programs the demo renders with, and the one currently
    // in use. current_shader is a raw pointer into these members, valid for
    // the Renderer's lifetime; callers check loaded() before use.
    ShaderProgram vertex_colour_shader;
    ShaderProgram solid_colour_shader;
    ShaderProgram lit_shader;
    ShaderProgram textured_shader;
    const ShaderProgram *current_shader = nullptr;

    // Creates the VAO/VBO and compiles/links the shader programs. Throws
    // std::runtime_error on any failure (the GL message is in the error
    // text). Must be called with a live GL context.
    void init();

    // Deletes the VAO and VBO (the shader programs delete themselves with
    // the object). Must be called with a live GL context; safe to call if
    // init() never ran (the ids are null-checked).
    ~Renderer();

    // Renderer holds GL objects that must not be shared or copied.
    Renderer() = default;
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    // Clears the colour and depth buffers to the given background colour
    // (0..1 floats; w is the alpha).
    void begin_frame(const glm::vec4 &background_colour);

    // Draws the mesh with the current shader program, uploading it to the
    // VBO only when the mesh changed since the last upload. Throws
    // std::runtime_error if no shader program is loaded (checked before any
    // GL state is touched, so a failed draw never leaves half-set state).
    //
    // mvp and model_view have already been computed by the camera and are
    // uploaded here alongside the mesh's own uniforms (solid colour for the
    // solid-colour shader; light direction/colour and ambient colour for the
    // lit shader; the material's base colour for the textured shader), so
    // the draw is one self-contained call. model_view is only read by the
    // lit shader (it transforms normals with it); the other shaders ignore
    // it. base_colour is only read by the textured shader.
    void draw(const MeshData &mesh, const glm::mat4 &mvp,
              const glm::mat4 &model_view, const glm::vec4 &solid_colour,
              const glm::vec3 &light_direction, const glm::vec3 &light_colour,
              const glm::vec3 &ambient_colour, const glm::vec3 &base_colour);

  private:
    // Generates the sample texture's pixels (a procedural checkerboard —
    // see texture.hh) and uploads them as a GL texture. Called once from
    // init(); the texture id is deleted in ~Renderer().
    void init_sample_texture();

    // The vertex array and buffer objects the meshes draw from.
    uint32_t vao_ = 0;
    uint32_t vbo_ = 0;

    // The sample texture (procedural checkerboard), uploaded once by
    // init_sample_texture() and sampled by the textured shader from unit 0.
    uint32_t sample_texture_ = 0;

    // The polygon type whose vertex data is currently uploaded to the VBO
    // (see draw). Initialised to a value that cannot match any real
    // PolygonType, so the first draw always uploads. (std::optional would
    // need <optional>; a sentinel int keeps the header dependency-free.)
    int uploaded_polygon_ = -1;
};