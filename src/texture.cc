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

// texture.hh's implementation: the checkerboard and grid pixel generation.

#include "texture.hh"

void generate_sample_texture(uint8_t *pixels) {
    // Checkerboard: a pixel is light or dark depending on the parity of its
    // square coordinates. Rows run along +u (x), columns along +v (y); the
    // first row written is UV v = 0, which is the texture's bottom row in GL's
    // convention (glTexImage2D's first pixel is (0, 0)).
    //
    // The two values are *soft* greys, not black-and-white: every shader mode
    // is texture-aware, so a harsh checker multiplied by the entity's colour
    // made the cubes read as noise (owner's visual-bug report, 2026-12-06).
    // The contrast is kept low enough that the pattern reads as texture
    // without fighting the entity's colour; the floor's grid is the pattern
    // that should carry contrast, not the cubes'.
    const int square_pixels = sample_texture_size / sample_texture_squares;
    for (int row = 0; row < sample_texture_size; ++row) {
        for (int col = 0; col < sample_texture_size; ++col) {
            const int square_row = row / square_pixels;
            const int square_col = col / square_pixels;
            const bool light = ((square_row + square_col) % 2) == 0;
            const uint8_t value = light ? 235 : 190;

            uint8_t *pixel =
                pixels + (static_cast<size_t>(row) * sample_texture_size + col) * 4;
            pixel[0] = value; // R
            pixel[1] = value; // G
            pixel[2] = value; // B
            pixel[3] = 255;   // A
        }
    }
}

void generate_grid_texture(uint8_t *pixels) {
    // One grid tile: a dark cell with a bright line along the tile's edge
    // pixels (the last row and last column). With REPEAT wrapping, each
    // tile's edge line sits next to the next tile's start, so the lines
    // form an even grid across the whole floor — one line per world unit
    // (the floor quad's UVs span 0..plane_uv_repeats, see polygon.cc).
    // The line is 2 pixels wide so it stays visible when the floor is
    // viewed at a shallow angle with NEAREST filtering.
    constexpr int line_pixels = 2;
    for (int row = 0; row < sample_texture_size; ++row) {
        for (int col = 0; col < sample_texture_size; ++col) {
            const bool on_edge =
                row >= sample_texture_size - line_pixels ||
                col >= sample_texture_size - line_pixels;
            const uint8_t value = on_edge ? 160 : 30;

            uint8_t *pixel =
                pixels + (static_cast<size_t>(row) * sample_texture_size + col) * 4;
            pixel[0] = value; // R
            pixel[1] = value; // G
            pixel[2] = value; // B
            pixel[3] = 255;   // A
        }
    }
}