#pragma once

#include "tgaimage.h"

#include <cstdint>

enum class AsciiColor { Monochrome, Indexed256, RGB };

// Maps a brightness byte to a printable glyph using measured bitmap coverage.
char ascii_glyph(std::uint8_t brightness);

// Convert to an xterm-style 256-colour palette index.
int ascii_palette_index(const TGAColor &color);

// CPU post-process: one glyph per averaged rectangular region of the image.
// Result is an ordinary bottom-left-origin RGB image, ready for TGA or OpenGL.
TGAImage render_ascii(const TGAImage &image, int columns, AsciiColor mode);
