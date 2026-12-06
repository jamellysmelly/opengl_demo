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
// about SDL, the window, the scene's contents, or the GUI — draw_scene()
// draws whatever Scene it is handed onto whatever context Platform made
// current.

#pragma once

#include "includes.hh"
#include "entity.hh"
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
    //
    // sky_shader is the sky pass (drawn by begin_frame() before the scene);
    // it is never current_shader — it is not a scene shader.
    ShaderProgram vertex_colour_shader;
    ShaderProgram solid_colour_shader;
    ShaderProgram lit_shader;
    ShaderProgram textured_shader;
    ShaderProgram sky_shader;
    const ShaderProgram *current_shader = nullptr;

    // Re-reads every shader file from disk and recompiles the programs
    // (asset hot-reload). The new program is compiled *before* the old one
    // is replaced, so a broken edit keeps the running program and reports
    // the failure instead of taking the renderer down with it. current_shader
    // keeps pointing at the same member (its address never changes); only
    // the program inside it is replaced. A failure is reported through
    // last_reload_error() (empty on success) and never thrown — the demo
    // keeps running with the previous programs. Must be called with a live
    // GL context.
    void reload_shaders();

    // The reason the last reload_shaders() call failed (empty when it
    // succeeded or was never called). For the GUI's status line.
    const std::string &last_reload_error() const {
        return this->last_reload_error_;
    }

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

    // Clears the colour and depth buffers to the given background colour,
    // then draws the sky gradient over it (the background colour tints the
    // horizon; see the .cc). The sky replaces the flat-clear look the demo
    // had before; with a failed sky compile the frame falls back to the
    // plain clear colour.
    void begin_frame(const glm::vec4 &background_colour);

    // The lighting the lit shader shades with (the GUI edits these; the
    // other shaders ignore them). The light direction is the direction the
    // light *travels* (eye space; the fragment shader negates it for the
    // dot product).
    struct Lighting {
        glm::vec3 direction = glm::vec3(-0.3f, -0.3f, -1.0f);
        glm::vec3 colour = glm::vec3(1.0f, 1.0f, 1.0f);
        glm::vec3 ambient = glm::vec3(0.1f, 0.1f, 0.1f);
    };

// Draws every entity in the scene with the current shader program.
    // For each entity: the MVP is the camera's projection times its
    // model-view times the entity's transform (so the camera moves the
    // whole view and each entity places itself within it), and the
    // entity's own material and colours are uploaded for the shaders that
    // read them. Every mode is texture-aware (the entity's texture is
    // bound for all of them); the lit shader additionally gets the normal
    // matrix (inverse-transpose of the entity's model-view 3x3 — correct
    // for any transform, scale included). Throws std::runtime_error if no
    // shader program is loaded (checked before any GL state is touched, so
    // a failed draw never leaves half-set state).
    //
    // camera_matrix is the camera's projection * model-view (the MVP
    // without the entity transform); camera_model_view is the same
    // model-view the lit shader's normal matrix derives from.
    //
    // The per-entity mesh upload is cached by polygon type (the meshes are
    // static), so a scene of N entities costs one upload per distinct
    // mesh type per frame at most.
    void draw_scene(const Scene &scene, const glm::mat4 &camera_matrix,
                    const glm::mat4 &camera_model_view,
                    const Lighting &lighting);

  private:
    // Draws one mesh with the current shader program: uploads it to the VBO
    // when the mesh changed since the last upload, binds the VAO, and issues
    // the draw. Every mode is texture-aware: the entity's texture (its
    // material's TextureKind) is bound for all of them, and the mode
    // decides the colour source it is multiplied by. The MVP and the
    // per-entity model-view (for the lit shader's normal matrix) are passed
    // per call, along with the entity's own colours; the light uniforms come
    // from the Lighting the scene draw was given. Called once per entity by
    // draw_scene().
    void draw_mesh(const MeshData &mesh, const glm::mat4 &mvp,
                   const glm::mat4 &model_view, const glm::vec4 &solid_colour,
                   const glm::vec3 &base_colour, TextureKind texture,
                   const Lighting &lighting);

    // Generates the sample texture's pixels (a procedural checkerboard —
    // see texture.hh) and the grid texture's pixels (a procedural floor
    // grid), uploading each as a GL texture. Called once from init(); the
    // texture ids are deleted in ~Renderer().
    void init_sample_texture();

    // The vertex array and buffer objects the meshes draw from.
    uint32_t vao_ = 0;
    uint32_t vbo_ = 0;

    // The sky pass's own VAO/VBO: one static full-screen triangle uploaded
    // once in init() (see the .cc). Separate from the mesh VAO because the
    // sky draws before every scene draw.
    uint32_t sky_vao_ = 0;
    uint32_t sky_vbo_ = 0;

    // The sky's zenith colour (fixed deep blue; the horizon comes from the
    // caller's background colour — see begin_frame()). No in-class glm
    // initialiser: glm constructors are not constant expressions (same rule
    // as the Camera's matrices), so this is set in init() instead.
    glm::vec3 sky_zenith_colour = glm::vec3(0.0f, 0.0f, 0.0f);

    // The sample texture (procedural checkerboard), uploaded once by
    // init_sample_texture() and sampled by the textured shader from unit 0.
    uint32_t sample_texture_ = 0;

    // The grid texture (procedural floor grid), uploaded alongside the
    // sample texture. The textured shader binds whichever the entity's
    // material picks (Material::texture — see texture.hh); the floor uses
    // the grid, everything else the checkerboard.
    uint32_t grid_texture_ = 0;

    // The polygon type whose vertex data is currently uploaded to the VBO
    // (see draw_mesh). Initialised to a value that cannot match any real
    // PolygonType, so the first draw always uploads. (std::optional would
    // need <optional>; a sentinel int keeps the header dependency-free.)
    int uploaded_polygon_ = -1;

    // The reason the last reload_shaders() call failed (empty on success;
    // see the public accessor).
    std::string last_reload_error_;
};