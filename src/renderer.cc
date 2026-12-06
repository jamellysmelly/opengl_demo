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
#include "texture.hh"

void Renderer::init() {
    // Default GL state: depth testing on, so the nearer cube faces are
    // drawn over the farther ones.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // Generate the vertex array and buffer objects used for the polygons.
    // Both the returned ids and the driver's error state are checked, and
    // either failure throws: treating a broken driver as fatal keeps it from
    // silently drawing nothing. The calls just above (glEnable/glDepthFunc)
    // cannot produce errors on a valid context, so any error here belongs to
    // the glGen calls.
    glGenVertexArrays(1, &this->vao_);
    glGenBuffers(1, &this->vbo_);
    uint32_t gen_error = glGetError();
    if (this->vao_ == 0 || this->vbo_ == 0 || gen_error != GL_NO_ERROR) {
        throw std::runtime_error(
            "glGenVertexArrays/glGenBuffers failed (driver returned id " +
            std::to_string(this->vao_) + "/" + std::to_string(this->vbo_) +
            ", GL error " + std::to_string(gen_error) + ")");
    }

    // The sky pass has its own VAO/VBO: one static full-screen triangle,
    // uploaded once here (clip-space positions + screen-Y per vertex). It is
    // separate from the mesh VAO because the sky is drawn every frame before
    // any mesh, and sharing the mesh's upload cache would fight it.
    glGenVertexArrays(1, &this->sky_vao_);
    glGenBuffers(1, &this->sky_vbo_);
    uint32_t sky_gen_error = glGetError();
    if (this->sky_vao_ == 0 || this->sky_vbo_ == 0 ||
        sky_gen_error != GL_NO_ERROR) {
        throw std::runtime_error(
            "glGenVertexArrays/glGenBuffers failed for the sky (driver "
            "returned id " +
            std::to_string(this->sky_vao_) + "/" + std::to_string(this->sky_vbo_) +
            ", GL error " + std::to_string(sky_gen_error) + ")");
    }
    glBindVertexArray(this->sky_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, this->sky_vbo_);
    // A triangle big enough to cover the viewport with three vertices: the
    // classic oversized screen-space triangle (the viewport is clipped to
    // the framebuffer anyway). Each vertex carries its screen-Y (-1 bottom,
    // +1 top) as the gradient parameter.
    constexpr float sky_vertices[] = {
        -1.0f, -1.0f, -1.0f, // bottom-left, screen-Y -1
         3.0f, -1.0f, -1.0f, // bottom-right (off-screen), screen-Y -1
        -1.0f,  3.0f,  1.0f, // top-left (off-screen), screen-Y +1
    };
    glBufferData(GL_ARRAY_BUFFER, sizeof(sky_vertices), sky_vertices,
                 GL_STATIC_DRAW);
    // Attribute 0: clip-space position (vec2), stride 12, offset 0.
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 3 * sizeof(float),
                          (void *)0);
    glEnableVertexAttribArray(0);
    // Attribute 1: screen-Y (float), stride 12, offset 8.
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 3 * sizeof(float),
                          (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    ShaderProgram::log_gl_error("sky buffer upload");

    // Compile and link the shader programs from their files on disk (the
    // shaders/ directory; see shaders.hh for the resolution order), then
    // default to the textured one: the game level's floor is a grid texture
    // (see Scene::build_game_level()), and the vertex-colour path draws it
    // as a flat gradient — the grid only reads under the textured shader.
    //
    // The sky program is part of the same all-or-nothing reload as the scene
    // programs: a failed reload keeps the running set (including the sky)
    // intact, same contract as the scene shaders.
    this->reload_shaders();
    this->current_shader = &this->textured_shader;

    // The sky's zenith: a fixed deep blue (the horizon end comes from the
    // GUI's background colour — see begin_frame()). Set in init() because
    // glm constructors are not constant expressions (no in-class initialiser
    // — the Camera's matrices follow the same rule).
    this->sky_zenith_colour = glm::vec3(0.10f, 0.16f, 0.35f);

    // Generate the procedural textures (the checkerboard sample and the
    // floor grid — see texture.hh) and upload them once. The textured
    // shader samples whichever the entity's material picks, from unit 0.
    this->init_sample_texture();
}

void Renderer::reload_shaders() {
    // Re-read every shader file and recompile. The compile happens into a
    // temporary program *before* the member is replaced, so a failed
    // reload (a syntax error in an edited file, a missing file) leaves the
    // running program untouched and reports through last_reload_error() —
    // the demo keeps running with the previous shaders instead of dying on
    // a bad edit. current_shader keeps pointing at the same member (its
    // address is stable); only the program inside it is swapped.
    //
    // The whole set is reloaded as one unit: a partial reload (some
    // programs new, some old) would be harder to reason about than an
    // all-or-nothing one, and the files change together in practice.
    this->last_reload_error_.clear();
    try {
        ShaderProgram vertex_colour(
            "vertex_colour", load_shader_file("vertex_colour.vert"),
            load_shader_file("vertex_colour.frag"));
        ShaderProgram solid_colour(
            "solid_colour", load_shader_file("solid_colour.vert"),
            load_shader_file("solid_colour.frag"));
        ShaderProgram lit("lit", load_shader_file("lit.vert"),
                          load_shader_file("lit.frag"));
        ShaderProgram textured(
            "textured", load_shader_file("textured.vert"),
            load_shader_file("textured.frag"));
        ShaderProgram sky("sky", load_shader_file("sky.vert"),
                          load_shader_file("sky.frag"));

        // Every program compiled: swap them in (the move assignment
        // deletes the old GL programs and the stale uniform-location
        // caches).
        this->vertex_colour_shader = std::move(vertex_colour);
        this->solid_colour_shader = std::move(solid_colour);
        this->lit_shader = std::move(lit);
        this->textured_shader = std::move(textured);
        this->sky_shader = std::move(sky);
    } catch (const std::exception &e) {
        this->last_reload_error_ = e.what();
        std::cerr << "Renderer::reload_shaders: " << e.what() << "\n";
    }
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
    if (this->sky_vao_ != 0) {
        glDeleteVertexArrays(1, &this->sky_vao_);
        this->sky_vao_ = 0;
    }
    if (this->sky_vbo_ != 0) {
        glDeleteBuffers(1, &this->sky_vbo_);
        this->sky_vbo_ = 0;
    }
    if (this->sample_texture_ != 0) {
        glDeleteTextures(1, &this->sample_texture_);
        this->sample_texture_ = 0;
    }
    if (this->grid_texture_ != 0) {
        glDeleteTextures(1, &this->grid_texture_);
        this->grid_texture_ = 0;
    }
}

void Renderer::begin_frame(const glm::vec4 &background_colour) {
    // Clear to the background colour first: the sky pass overwrites every
    // pixel, but the clear keeps the depth buffer's companion state honest
    // and gives any future skip-a-sky path a sane backdrop.
    glClearColor(background_colour.x, background_colour.y, background_colour.z,
                 background_colour.w);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // The sky: a full-screen gradient (horizon -> zenith) drawn *before* the
    // scene, replacing the flat clear colour that made the world feel like it
    // floated in a void (owner's visual-bug report, 2026-12-06). Screen
    // space, so no camera matrices; depth test off and drawn at the far
    // plane, so the scene always covers it.
    if (this->sky_shader.loaded() && this->sky_vao_ != 0) {
        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(this->sky_vao_);
        glUseProgram(this->sky_shader.id());
        glUniform3f(this->sky_shader.uniform_location("horizon_colour"),
                    background_colour.x, background_colour.y,
                    background_colour.z);
        glUniform3f(this->sky_shader.uniform_location("zenith_colour"),
                    sky_zenith_colour.x, sky_zenith_colour.y,
                    sky_zenith_colour.z);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
        ShaderProgram::log_gl_error("sky draw");
    }
}

void Renderer::draw_scene(const Scene &scene, const glm::mat4 &camera_matrix,
                          const glm::mat4 &camera_model_view,
                          const Lighting &lighting) {
    // Check the shader *before* touching any GL state: the pointer is a raw
    // pointer that could in principle be null, and an unloaded program
    // (id 0) would make glUseProgram a silent no-op. Binding/uploading the
    // VBO first and checking after would mutate GL state on a context that
    // may not be usable.
    if (this->current_shader == nullptr || !this->current_shader->loaded()) {
        throw std::runtime_error("Renderer::draw_scene: no current shader "
                                 "program");
    }

    // Draw every entity. The per-entity MVP is the camera's projection *
    // model-view times the entity's transform (glm multiplies right-to-left:
    // the entity's transform places the vertex in world space first, then
    // the camera's model-view moves it into eye space, then the projection
    // projects it). The lit shader's normal matrix derives from the same
    // model-view * the entity's transform.
    for (size_t i = 0; i < scene.size(); ++i) {
        const Entity &entity = scene.get(i);
        if (entity.mesh == nullptr) {
            // An entity with no mesh draws nothing (the Scene never builds
            // one; this guards against a hand-constructed Entity).
            continue;
        }
        glm::mat4 entity_mvp =
            camera_matrix * entity.transform();
        glm::mat4 entity_model_view =
            camera_model_view * entity.transform();
        this->draw_mesh(*entity.mesh, entity_mvp, entity_model_view,
                        entity.solid_colour, entity.material.base_colour,
                        entity.material.texture, lighting);
    }
}

void Renderer::draw_mesh(const MeshData &mesh, const glm::mat4 &mvp,
                         const glm::mat4 &model_view,
                         const glm::vec4 &solid_colour,
                         const glm::vec3 &base_colour, TextureKind texture,
                         const Lighting &lighting) {
    // Bind the VAO, then the VBO.
    glBindVertexArray(this->vao_);
    glBindBuffer(GL_ARRAY_BUFFER, this->vbo_);

    // Upload the mesh's vertices, but only when the mesh changed since the
    // last upload. The data is static per polygon type (GL's STATIC_DRAW
    // hint says exactly that), so re-uploading every frame would
    // reallocate the buffer store for nothing. The attribute pointers are
    // part of the VAO state, so they only need setting alongside the upload.
    // (44 bytes per vertex: 11 floats x 4 bytes = position + normal +
    // colour + UV.)
    const int polygon_id = mesh.polygon_id;
    if (this->uploaded_polygon_ != polygon_id) {
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(mesh.vertex_count * 44),
                     mesh.vertices, GL_STATIC_DRAW);

        // Attribute 0: position (3 floats), stride 44, offset 0.
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                              (void *)0);
        glEnableVertexAttribArray(0);
        // Attribute 1: normal (3 floats), stride 44, offset 12. Only the
        // lit shader declares it; an enabled array no active program reads
        // is harmless (GL only fetches what a program uses), so one upload
        // layout serves every shader.
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                              (void *)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        // Attribute 2: colour (3 floats), stride 44, offset 24.
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                              (void *)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);
        // Attribute 3: UV (2 floats), stride 44, offset 36. Every shader
        // declares it now (all modes are texture-aware).
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                              (void *)(9 * sizeof(float)));
        glEnableVertexAttribArray(3);

        this->uploaded_polygon_ = polygon_id;
    }

    // Use the current shader program (already validated by draw_scene())
    // and upload the MVP and the mesh's own uniforms.
    glUseProgram(this->current_shader->id());
    glUniformMatrix4fv(ShaderProgram::static_uniform_location(
                           this->current_shader->id(), "MVP"),
                       1, GL_FALSE, glm::value_ptr(mvp));

    // Every shader mode is texture-aware: bind the entity's texture and
    // point the sampler at unit 0 for all of them (the floor's grid reads
    // in every mode; the mode decides the colour source the texture is
    // multiplied by — see the fragment shaders).
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,
                 texture == TextureKind::Grid ? this->grid_texture_
                                              : this->sample_texture_);
    glUniform1i(ShaderProgram::static_uniform_location(
                    this->current_shader->id(), "texture_unit"),
                0);

    if (this->current_shader == &this->solid_colour_shader) {
        int32_t colour_index =
            this->solid_colour_shader.uniform_location("solid_colour");
        glUniform3f(colour_index, solid_colour.x, solid_colour.y,
                    solid_colour.z);
    } else if (this->current_shader == &this->lit_shader) {
        // The lit shader transforms normals with the model-view matrix and
        // shades with the light's direction and colours. The light
        // direction is the direction the light *travels* (eye space); the
        // fragment shader negates it for the dot product.
        //
        // The normal matrix is the inverse-transpose of the model-view's
        // upper-left 3x3: with per-entity transforms (and any scale) the
        // plain 3x3 is no longer a correct normal transform, so the
        // inverse-transpose is computed here. (glm::transpose(glm::inverse)
        // is the standard normal-matrix recipe.)
        glm::mat3 normal_matrix =
            glm::transpose(glm::inverse(glm::mat3(model_view)));
        glUniformMatrix3fv(this->lit_shader.uniform_location("normal_matrix"),
                           1, GL_FALSE, glm::value_ptr(normal_matrix));
        glUniform3f(this->lit_shader.uniform_location("light_direction"),
                    lighting.direction.x, lighting.direction.y,
                    lighting.direction.z);
        glUniform3f(this->lit_shader.uniform_location("light_colour"),
                    lighting.colour.x, lighting.colour.y, lighting.colour.z);
        glUniform3f(this->lit_shader.uniform_location("ambient_colour"),
                    lighting.ambient.x, lighting.ambient.y,
                    lighting.ambient.z);
    } else if (this->current_shader == &this->textured_shader) {
        // The textured shader's colour source is the material's base colour
        // (the texture itself is already bound above, like every mode).
        glUniform3f(this->textured_shader.uniform_location("base_colour"),
                    base_colour.x, base_colour.y, base_colour.z);
    }

    // Draw all the mesh's vertices as triangles (no indices: the data is
    // already per-triangle).
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.vertex_count));

    ShaderProgram::log_gl_error("renderer draw");

    // Unbind for future use.
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void Renderer::init_sample_texture() {
    // Upload both procedural textures the textured shader can sample: the
    // checkerboard (the default) and the grid (the floor's). Each is a
    // sample_texture_size^2 RGBA8 texture with mipmaps and repeat wrapping
    // (the UVs tile — the floor's grid cells rely on it); the filtering
    // parameters are set per texture below (see the mipmap comment there).
    auto upload = [](uint32_t &id, const char *name,
                     void (*generate)(uint8_t *)) {
        std::vector<uint8_t> pixels(
            static_cast<size_t>(sample_texture_size) * sample_texture_size * 4);
        generate(pixels.data());

        glGenTextures(1, &id);
        uint32_t gen_error = glGetError();
        if (id == 0 || gen_error != GL_NO_ERROR) {
            throw std::runtime_error(
                std::string("glGenTextures failed for the ") + name +
                " texture (driver returned id " + std::to_string(id) +
                ", GL error " + std::to_string(gen_error) + ")");
        }

        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sample_texture_size,
                     sample_texture_size, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     pixels.data());

        // Mipmaps + a linear min filter: the textures are sampled at
        // grazing angles (the floor at a shallow view, the cubes' top
        // faces), where NEAREST without mipmaps aliases badly — the grid
        // lines broke up and the checker shimmered (owner's visual-bug
        // report, 2026-12-06). MAG stays NEAREST so the pattern is still
        // crisp up close; the min filter picks mip levels as the surface
        // shrinks, which is exactly what kills the distance aliasing.
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glBindTexture(GL_TEXTURE_2D, 0);

        // The temporary lives to the end of the full expression, so the
        // pointer stays valid for the call.
        ShaderProgram::log_gl_error(
            (std::string(name) + " texture upload").c_str());
    };

    upload(this->sample_texture_, "sample", generate_sample_texture);
    upload(this->grid_texture_, "grid", generate_grid_texture);
}