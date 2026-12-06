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

// The sample texture: generated procedurally, no image files (decision —
// see TODO.md: no image library fits the pinned-tarball dependency policy,
// so file-based loading is a later explicit decision).
// The pixels are a classic checkerboard, which makes texture coordinate
// errors (flipped UVs, wrong wrapping) obvious at a glance.

// The sample texture's size in pixels per side (a power of two, though GL
// 4.3 does not require it).
inline constexpr int sample_texture_size = 64;

// The number of checkerboard squares across the texture (an even number,
// so the pattern tiles seamlessly when UVs wrap).
inline constexpr int sample_texture_squares = 8;

// Fills `pixels` (sample_texture_size^2 RGBA bytes, row-major, first row
// is UV v = 0) with the checkerboard pattern. Pure data: no GL, no
// allocation — the caller owns the buffer.
void generate_sample_texture(uint8_t *pixels);

// The grid texture: one tile of the floor's grid pattern, the same size as
// the sample texture. A dark cell with a bright line along its +u and +v
// edges; because the texture wraps with REPEAT and the floor quad's UVs run
// 0..plane_uv_repeats (one UV unit per world unit — see polygon.cc), the
// lines form a seamless grid across the whole floor.
// Fills `pixels` (sample_texture_size^2 RGBA bytes, same layout as
// generate_sample_texture). Pure data: no GL, no allocation.
void generate_grid_texture(uint8_t *pixels);

// Which procedural texture an entity's material samples (the Renderer owns
// one GL texture per kind; Material picks). Kept as an enum, not a GL id:
// the texture layer must not know about GL.
enum class TextureKind { Checkerboard = 0, Grid = 1 };
