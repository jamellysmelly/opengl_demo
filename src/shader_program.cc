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

#include "shader_program.hh"

ShaderProgram::ShaderProgram(std::string name, std::string vertex_source,
                             std::string fragment_source)
    : name_(std::move(name)) {
    // Compile both stages first: if either fails we throw before touching
    // the program object, so the caller sees the stage that went wrong.
    uint32_t vertex_shader =
        compile_shader(GL_VERTEX_SHADER, vertex_source.c_str(), "vertex");
    uint32_t fragment_shader =
        compile_shader(GL_FRAGMENT_SHADER, fragment_source.c_str(), "fragment");

    // Create the program object, attach both shaders, and link.
    program_id_ = glCreateProgram();
    glAttachShader(program_id_, vertex_shader);
    glAttachShader(program_id_, fragment_shader);
    glLinkProgram(program_id_);

    int32_t success = 0;
    glGetProgramiv(program_id_, GL_LINK_STATUS, &success);
    // The individual shaders are no longer needed once linked into the
    // program; the program keeps its own copy of them.
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    if (success == 0) {
        // Fetch and report the link log before giving up. (log_length is
        // the byte size including the trailing NUL, so a log of length <= 1
        // is empty.)
        int32_t log_length = 0;
        glGetProgramiv(program_id_, GL_INFO_LOG_LENGTH, &log_length);
        if (log_length > 1) {
            std::string log(static_cast<size_t>(log_length), ' ');
            glGetProgramInfoLog(program_id_, log_length, nullptr,
                                &log[0]);
            std::cerr << name_ << " shader link log:\n" << log << "\n";
        }
        // Destroy the failed program so this object stays empty (id 0).
        glDeleteProgram(program_id_);
        program_id_ = 0;
        throw std::runtime_error(name_ + " shader link error");
    }

    std::cout << "Compiled and linked shader program: " << name_ << "\n";
}

ShaderProgram::ShaderProgram(ShaderProgram &&other) noexcept
    : name_(std::move(other.name_)),
      program_id_(other.program_id_),
      uniform_locations_(std::move(other.uniform_locations_)) {
    // Take ownership of the GL object id; the moved-from object no longer
    // owns it, so its destructor will not delete the program twice.
    other.program_id_ = 0;
    other.uniform_locations_.clear();
}

ShaderProgram &ShaderProgram::operator=(ShaderProgram &&other) noexcept {
    if (this != &other) {
        // Release any program we already own before adopting the new one.
        if (program_id_ != 0) {
            glDeleteProgram(program_id_);
        }
        name_ = std::move(other.name_);
        program_id_ = other.program_id_;
        uniform_locations_ = std::move(other.uniform_locations_);
        // The source object is left empty so it deletes nothing on
        // destruction (same reasoning as in the move constructor).
        other.program_id_ = 0;
        other.uniform_locations_.clear();
    }
    return *this;
}

ShaderProgram::~ShaderProgram() {
    if (program_id_ != 0) {
        glDeleteProgram(program_id_);
        program_id_ = 0;
    }
}

int32_t ShaderProgram::uniform_location(const char *name) const {
    // GL uniform locations are stable for the lifetime of the program, so
    // the first lookup's result can be cached forever (even in a const
    // method, via the mutable map).
    auto it = uniform_locations_.find(name);
    if (it != uniform_locations_.end()) {
        return it->second;
    }
    int32_t location =
        static_uniform_location(program_id_, name);
    uniform_locations_.emplace(name, location);
    return location;
}

int32_t ShaderProgram::static_uniform_location(uint32_t program_id,
                                               const char *name) {
    // Returns -1 when the program has no uniform by that name (GL
    // convention); uploading to -1 is a no-op the driver ignores.
    return static_cast<int32_t>(glGetUniformLocation(program_id, name));
}

void ShaderProgram::log_gl_error(const char *context) {
    // glGetError() reports one error (the most recent) and clears it. Call
    // this after a GL call you want to audit; a clean run prints nothing.
    uint32_t error = glGetError();
    if (error != GL_NO_ERROR) {
        std::cerr << "GL error after " << context << ": " << error
                  << " (0x" << std::hex << error << std::dec << ")\n";
    }
}

uint32_t ShaderProgram::compile_shader(uint32_t type, const char *source,
                                       const char *stage_name) {
    uint32_t shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int32_t success = 0;
    int32_t log_length = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_length);

    // log_length includes the trailing NUL, so a log of length <= 1 is
    // empty and there is nothing to print.
    if (log_length > 1) {
        std::string log(static_cast<size_t>(log_length), ' ');
        glGetShaderInfoLog(shader, log_length, nullptr, &log[0]);
        std::cerr << stage_name << " shader log:\n" << log << "\n";
    }

    if (success == 0) {
        glDeleteShader(shader);
        throw std::runtime_error(std::string(stage_name) +
                                 " shader compile error");
    }
    return shader;
}
