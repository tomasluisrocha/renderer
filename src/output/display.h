#pragma once

#include "output/ascii.h"
#include <string_view>

enum class DisplayMode { Normal, Depth, Ascii, Ascii256, AsciiRGB };

constexpr std::string_view mode_name(DisplayMode mode)
{
    switch (mode)
    {
        case DisplayMode::Normal: return "normal";
        case DisplayMode::Depth: return "depth";
        case DisplayMode::Ascii: return "ascii";
        case DisplayMode::Ascii256: return "ascii256";
        case DisplayMode::AsciiRGB: return "asciirgb";
    }
    return "normal";
}

constexpr AsciiColor ascii_color(DisplayMode mode)
{
    if (mode == DisplayMode::Ascii256) return AsciiColor::Indexed256;
    if (mode == DisplayMode::AsciiRGB) return AsciiColor::RGB;
    return AsciiColor::Monochrome;
}
