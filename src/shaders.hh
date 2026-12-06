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

// Loads the GLSL shader files the demo renders with. The sources live in the
// shaders/ directory next to the executable (shaders.hh is gone: the
// programs are files on disk, not C++ strings).
//
// Resolution order (first hit wins):
//   1. <executable directory>/shaders/<name>
//   2. <source tree>/shaders/<name> (DEMO_SHADERS_DIR, baked in by CMake;
//      lets the binary run from the build tree without copying shaders)
//
// A missing or unreadable file throws std::runtime_error naming every path
// that was tried, so a broken install says exactly what to fix.

// Reads one shader file and returns its full contents. `name` is a bare
// file name (e.g. "vertex_colour.vert"). Throws std::runtime_error when no
// candidate path could be read.
std::string load_shader_file(const std::string &name);