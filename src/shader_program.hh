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

// Compiles, links and wraps a vertex + fragment shader pair in an RAII
// ShaderProgram object. Throws std::runtime_error (with the GL log included)
// if any stage fails.
//
// This file also holds the small GL helpers the rest of the project uses to
// keep GL calls auditable: log_gl_error() reports a GL error at a specific
// point, and the static uniform_location() variants resolve a uniform by
// name.
class ShaderProgram {
  public:
    // Default-constructs an empty (unloaded) program. The 3-argument
    // constructor below builds one from source.
    ShaderProgram() = default;

    // Compiles the vertex and fragment sources, links them into a program,
    // and caches the name for error messages. Throws std::runtime_error if
    // either stage fails (the GL log is printed before the throw).
    ShaderProgram(std::string name, std::string vertex_source,
                  std::string fragment_source);

    // A GL program is just an integer id, so moving it is cheap and safe.
    // The moved-from object is left in a valid empty state (id 0), so its
    // destructor deletes nothing.
    ShaderProgram(ShaderProgram &&other) noexcept;
    ShaderProgram &operator=(ShaderProgram &&other) noexcept;

    ShaderProgram(const ShaderProgram &) = delete;
    ShaderProgram &operator=(const ShaderProgram &) = delete;

    ~ShaderProgram();

    uint32_t id() const { return program_id_; }

    // True if a program was successfully loaded.
    bool loaded() const { return program_id_ != 0; }

    // Returns the uniform location for this program, caching it. Returns
    // -1 if the uniform is absent. Marked const (the cache is `mutable`):
    // resolving a location does not logically change the program, but the
    // first call pays a glGetUniformLocation and later calls hit the map.
    int32_t uniform_location(const char *name) const;

    // Returns the uniform location for a raw program id (not cached).
    static int32_t static_uniform_location(uint32_t program_id,
                                           const char *name);

    // Logs the current GL error if there is one.
    static void log_gl_error(const char *context);

  private:
    // Compiles one shader stage (vertex or fragment). Prints the GL log to
    // stderr on failure and throws std::runtime_error; on success returns
    // the shader object id (caller deletes it after linking).
    static uint32_t compile_shader(uint32_t type, const char *source,
                                   const char *stage_name);

    std::string name_;
    uint32_t program_id_ = 0;
    mutable std::unordered_map<std::string, int32_t> uniform_locations_;
};
