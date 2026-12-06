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

// shaders.hh's implementation: resolve a shader file name against the
// candidate directories and read the first one that exists.

#include "shaders.hh"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

// The source-tree shaders/ directory, baked in by CMake (absolute path on
// the build machine). The fallback keeps the binary runnable straight from
// the build tree without copying the shaders next to it; an empty value
// (a build configured without the define) skips candidate 2.
#ifndef DEMO_SHADERS_DIR
#define DEMO_SHADERS_DIR ""
#endif

namespace {

// The candidate shaders/ directories, in resolution order: next to the
// executable first (the portable-install case), then the source tree (build-
// tree convenience). SDL_GetBasePath() returns a pointer to SDL's internal
// cache (see SDL_filesystem.c): valid for the process lifetime, never freed
// by the caller.
std::vector<std::filesystem::path> candidate_dirs() {
    std::vector<std::filesystem::path> dirs;
    if (const char *base = SDL_GetBasePath()) {
        dirs.emplace_back(base) /= "shaders";
    }
    if (DEMO_SHADERS_DIR[0] != '\0') {
        dirs.emplace_back(DEMO_SHADERS_DIR);
    }
    return dirs;
}

} // namespace

std::string load_shader_file(const std::string &name) {
    std::vector<std::string> tried;
    for (const std::filesystem::path &dir : candidate_dirs()) {
        std::filesystem::path path = dir / name;
        tried.push_back(path.string());

        std::ifstream file(path, std::ios::binary);
        if (!file) {
            continue;
        }
        std::ostringstream contents;
        contents << file.rdbuf();
        return contents.str();
    }

    // Nothing worked: name every path tried, so a broken install says
    // exactly where the files should be.
    std::string message =
        "load_shader_file: could not read '" + name + "'; tried:";
    for (const std::string &path : tried) {
        message += "\n  " + path;
    }
    throw std::runtime_error(message);
}