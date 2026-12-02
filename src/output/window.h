#pragma once

#include "output/display.h"

// Display already-rendered images. No scene rasterization happens here.
int show_window(const TGAImage &framebuffer, const TGAImage &depth,
                const TGAImage &ascii_source, DisplayMode mode, int columns);
