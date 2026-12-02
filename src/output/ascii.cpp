#include "output/ascii.h"
#include "output/glyphs.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace
{
    using ascii_font::glyphs;

    // Coverage is measured from the exact bitmaps we display, not guessed
    // from a character ramp. Normalize to the densest available ASCII glyph.
    constexpr auto make_lookup()
    {
        std::array<int, glyphs.size()> coverage{};
        int max_coverage = 0;
        for (std::size_t i = 0; i < glyphs.size(); ++i)
        {
            for (auto row : glyphs[i])
                coverage[i] += std::popcount(row);
            max_coverage = std::max(max_coverage, coverage[i]);
        }

        std::array<char, 256> lookup{};
        for (int brightness = 0; brightness < 256; ++brightness)
        {
            int best = 0;
            int best_error = 255 * max_coverage + 1;
            for (std::size_t i = 0; i < glyphs.size(); ++i)
            {
                int error = brightness * max_coverage - coverage[i] * 255;
                if (error < 0)
                    error = -error;
                if (error < best_error)
                {
                    best_error = error;
                    best = static_cast<int>(i);
                }
            }
            lookup[brightness] = static_cast<char>(best + 32);
        }
        return lookup;
    }

    constexpr auto brightness_lookup = make_lookup();

    constexpr TGAColor rgb(int r, int g, int b)
    {
        return {static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(g),
                static_cast<std::uint8_t>(r), 255};
    }

    constexpr auto make_palette()
    {
        std::array<TGAColor, 256> palette{};
        constexpr int base[16][3] = {
            {0,0,0}, {128,0,0}, {0,128,0}, {128,128,0},
            {0,0,128}, {128,0,128}, {0,128,128}, {192,192,192},
            {128,128,128}, {255,0,0}, {0,255,0}, {255,255,0},
            {0,0,255}, {255,0,255}, {0,255,255}, {255,255,255}
        };
        for (int i = 0; i < 16; ++i)
            palette[i] = rgb(base[i][0], base[i][1], base[i][2]);
        constexpr int levels[] = {0, 95, 135, 175, 215, 255};
        for (int r = 0; r < 6; ++r)
            for (int g = 0; g < 6; ++g)
                for (int b = 0; b < 6; ++b)
                    palette[16 + 36*r + 6*g + b] = rgb(levels[r], levels[g], levels[b]);
        for (int i = 0; i < 24; ++i)
            palette[232+i] = rgb(8+10*i, 8+10*i, 8+10*i);
        return palette;
    }

    constexpr auto palette = make_palette();

    TGAColor average_cell(const TGAImage &image, int x0, int y0, int x1, int y1)
    {
        int sums[3] = {};
        int count = 0;
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x)
            {
                const auto color = image.get(x, y);
                for (int c = 0; c < 3; ++c)
                    sums[c] += color[color.bytespp == 1 ? 0 : c];
                ++count;
            }
        return rgb(sums[2]/count, sums[1]/count, sums[0]/count);
    }

    TGAColor glyph_color(TGAColor color, AsciiColor mode)
    {
        if (mode == AsciiColor::Monochrome)
            return rgb(255,255,255);
        // Let glyph density carry brightness; retain the original hue while
        // avoiding an additional darkening from a dark foreground colour.
        const int peak = std::max({color[0], color[1], color[2]});
        if (peak != 0)
            for (int c = 0; c < 3; ++c)
                color[c] = static_cast<std::uint8_t>(255 * color[c] / peak);
        if (mode == AsciiColor::Indexed256)
            return palette[ascii_palette_index(color)];
        return color;
    }
}

char ascii_glyph(std::uint8_t brightness)
{
    return brightness_lookup[brightness];
}

int ascii_palette_index(const TGAColor &color)
{
    int best = 0;
    int best_error = 3 * 255 * 255 + 1;
    for (int i = 0; i < 256; ++i)
    {
        int error = 0;
        for (int c = 0; c < 3; ++c)
        {
            int diff = color[c] - palette[i][c];
            error += diff * diff;
        }
        if (error < best_error)
        {
            best_error = error;
            best = i;
        }
    }
    return best;
}

TGAImage render_ascii(const TGAImage &image, int columns, AsciiColor mode)
{
    if (image.width() <= 0 || image.height() <= 0 || columns <= 0)
        throw std::invalid_argument("ASCII rendering requires a nonempty image and positive column count");

    using namespace ascii_font;
    columns = std::min({columns, image.width(), 512});
    int rows = std::clamp(static_cast<int>(std::lround(
        static_cast<double>(columns) * width * image.height() / (height * image.width()))),
        1, std::min(image.height(), 512));
    TGAImage result(columns * width, rows * height, TGAImage::RGB);

    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < columns; ++col)
        {
            const auto color = average_cell(image,
                col * image.width() / columns, row * image.height() / rows,
                (col+1) * image.width() / columns, (row+1) * image.height() / rows);
            const auto brightness = static_cast<std::uint8_t>(std::lround(
                0.2126 * color[2] + 0.7152 * color[1] + 0.0722 * color[0]));
            const auto &glyph = glyphs[ascii_glyph(brightness) - 32];
            const auto foreground = glyph_color(color, mode);

            for (int y = 0; y < 7; ++y)
                for (int x = 0; x < 5; ++x)
                    if (glyph[y] & (1u << (4-x)))
                        result.set(col * width + x, row * height + (height-1-y), foreground);
        }
    return result;
}
