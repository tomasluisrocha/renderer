#include <algorithm>
#include <charconv>
#include <filesystem>
#include <string>
#include <string_view>
#include <iostream>
#include <limits>
#include <vector>
#include "rasterizer.h"
#include "model.h"
#include "output/display.h"
#ifdef TINYRENDERER_VIEWER
#include "output/window.h"
#endif

constexpr TGAColor white = {255, 255, 255, 255}; // attention, BGRA order
constexpr TGAColor green = {0, 255, 0, 255};
constexpr TGAColor red = {0, 0, 255, 255};
constexpr TGAColor blue = {255, 128, 64, 255};
constexpr TGAColor yellow = {0, 200, 255, 255};

// Paints every fragment of a triangle with one flat color
struct RandomShader : IShader
{
	const Model &model;
	TGAColor color = {};
	vec3 tri[3]; // triangle in eye coordinates

	RandomShader(const Model &m) : model(m) {}

	// Runs once per triangle corner: object coordinates in, clip coordinates out
	vec4 vertex(const int face, const int vert)
	{
		vec4 v = model.get_vert(face, vert); // current vertex in object coordinates
		vec4 gl_Position = ModelView * v;
		tri[vert] = gl_Position.xyz();	  // in eye coordinates
		return Perspective * gl_Position; // in clip coordinates
	}

	std::pair<bool, TGAColor> fragment(const vec3 bar) const override
	{
		return {false, color}; // do not discard the pixel
	}
};

struct PhongShader : IShader
{
	const Model &model;
	vec3 L;
	vec3 camera;
	double shine_exp;

	vec3 tri[3]; // triangle in eye coordinates
	vec2 uv_tri[3];

	PhongShader(const Model &model, const vec3 &light, double shine_exp, double cam_dist)
		: model(model),
		  L(unit_v((ModelView * vec4{light.x, light.y, light.z, 0.})).xyz()),
		  camera{0, 0, cam_dist},
		  shine_exp(shine_exp)
	{
	}

	vec4 vertex(const int face, const int vert)
	{
		uv_tri[vert] = model.get_uv(face, vert);
		vec4 gl_Position = ModelView * model.get_vert(face, vert);
		tri[vert] = gl_Position.xyz();
		return Perspective * gl_Position; // in clip coordinates
	}

	std::pair<bool, TGAColor> fragment(const vec3 bar) const override
	{
		vec2 uv = uv_tri[0] * bar.x + uv_tri[1] * bar.y + uv_tri[2] * bar.z;
		TGAColor gl_FragColor = model.get_color(uv);
		if (gl_FragColor.bytespp == 4 && gl_FragColor[3] < 128)
			return {true, {}};
		double spec_map = model.get_specular(uv);
		vec3 N = unit_v(ModelView * model.get_normal(uv)).xyz();
		vec3 P = tri[0] * bar.x + tri[1] * bar.y + tri[2] * bar.z;

		// Ambient
		double ambient = .4;

		// Diffuse
		double diffuse_dot = N * L;
		double diffuse = std::max(0.0, diffuse_dot);

		double specular = 0.0;
		if (diffuse_dot > 0.0)
		{
			vec3 R = unit_v(N * (2.0 * diffuse_dot) - L);
			vec3 V = unit_v(camera - P);
			double cos_beta = std::max(0.0, R * V);
			specular = std::pow(cos_beta, shine_exp) * (0.5 + 2.0 * spec_map);
		}

		double total_light = ambient + diffuse + specular;

		for (int channel : {0, 1, 2})
		{
			gl_FragColor[channel] = static_cast<unsigned char>(
				std::min(255.0, gl_FragColor[channel] * total_light));
		}
		return {false, gl_FragColor}; // do not discard the pixel
	}
};

TGAImage
draw_zbuffer(const std::vector<double> &depth, int width, int height)
{
	TGAImage zbuffer_img(width, height, TGAImage::GRAYSCALE); // starts all black

	// Find the depth range of the pixels that were actually written
	double min_z = std::numeric_limits<double>::max();
	double max_z = ZBUFFER_EMPTY;
	for (double z : depth)
	{
		if (z != ZBUFFER_EMPTY)
		{
			min_z = std::min(min_z, z);
			max_z = std::max(max_z, z);
		}
	}

	// Nothing was drawn: return the black image
	if (max_z == ZBUFFER_EMPTY)
		return zbuffer_img;

	// If every written pixel has the same depth, avoid dividing by zero
	double range = max_z - min_z;
	if (range == 0)
		range = 1;

	for (int x = 0; x < width; x++)
	{
		for (int y = 0; y < height; y++)
		{
			double z = depth[x + y * width];
			if (z != ZBUFFER_EMPTY)
			{
				unsigned char val = static_cast<unsigned char>(255.0 * (z - min_z) / range);
				zbuffer_img.set(x, y, {val});
			}
		}
	}

	return zbuffer_img;
}

namespace
{
    void print_usage(const char *program)
    {
        std::cout << "Usage: " << program << " [options] model.obj [model2.obj ...]\n"
                     "  --headless        Export images without opening a window\n"
                     "  --mode MODE       normal, depth, ascii, ascii256, asciirgb\n"
                     "  --columns N       ASCII columns (20-400; default 120)\n"
                     "  --help            Show this help\n";
    }
}

int main(int argc, char **argv)
{
    bool headless = false;
    DisplayMode mode = DisplayMode::Normal;
    int columns = 120;
    std::vector<std::string> models;

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (arg == "--help")
        {
            print_usage(argv[0]);
            return 0;
        }
        if (arg == "--headless")
            headless = true;
        else if (arg == "--mode" && i + 1 < argc)
        {
            const std::string_view name = argv[++i];
            bool found = false;
            for (auto candidate : {DisplayMode::Normal, DisplayMode::Depth, DisplayMode::Ascii,
                                   DisplayMode::Ascii256, DisplayMode::AsciiRGB})
                if (name == mode_name(candidate))
                {
                    mode = candidate;
                    found = true;
                    break;
                }
            if (!found)
            {
                std::cerr << "Unknown display mode: " << name << '\n';
                return 1;
            }
        }
        else if (arg == "--columns" && i + 1 < argc)
        {
            const std::string_view value = argv[++i];
            const auto [end, error] = std::from_chars(value.data(), value.data()+value.size(), columns);
            if (error != std::errc{} || end != value.data()+value.size() || columns < 20 || columns > 400)
            {
                std::cerr << "Expected an ASCII column count between 20 and 400\n";
                return 1;
            }
        }
        else if (arg.starts_with("-"))
        {
            std::cerr << "Unknown or incomplete option: " << arg << '\n';
            return 1;
        }
        else
            models.emplace_back(arg);
    }

    if (models.empty())
    {
        print_usage(argv[0]);
        return 1;
    }

#ifndef TINYRENDERER_VIEWER
    if (!headless)
        std::cout << "Viewer disabled at build time; exporting images only.\n";
    headless = true;
#endif

	constexpr int width = 800; // output image size
	constexpr int height = 800;
	constexpr vec3 light{1, 1, 1};
	constexpr vec3 eye{-1, 0, 2};	// camera position
	constexpr vec3 center{0, 0, 0}; // point the camera looks at
	constexpr vec3 up{0, 1, 0};		// camera up vector

	lookat(eye, center, up);											   // build the ModelView   matrix
	init_perspective(norm(eye - center));								   // build the Perspective matrix
	init_viewport(width / 16, height / 16, width * 7 / 8, height * 7 / 8); // build the Viewport    matrix
	init_zbuffer(width, height);
	TGAImage framebuffer(width, height, TGAImage::RGB, {177, 195, 209, 255});

	for (const auto &path : models)
    {
        Model model(path);
        if (model.nfaces() == 0)
        {
            std::cerr << "No faces loaded from " << path << '\n';
            return 1;
        }
		PhongShader shader(model, light, 35.0, norm(eye-center));
		for (int f = 0; f < model.nfaces(); f++)
		{										  // iterate through all facets
			Triangle clip = {shader.vertex(f, 0), // assemble the primitive
							 shader.vertex(f, 1),
							 shader.vertex(f, 2)};
			rasterize(clip, shader, framebuffer); // rasterize the primitive
		}
	}

    const TGAImage zbuffer_tga = draw_zbuffer(zbuffer, width, height);
    std::error_code directory_error;
    std::filesystem::create_directories("output", directory_error);
    if (directory_error)
    {
        std::cerr << "Could not create output/: " << directory_error.message() << '\n';
        return 1;
    }
    if (!framebuffer.write_tga_file("output/framebuffer.tga") ||
        !zbuffer_tga.write_tga_file("output/zbuffer.tga"))
        return 1;

    // ASCII uses a black background while the original render retains its
    // existing clear colour. The depth buffer distinguishes untouched pixels.
    TGAImage ascii_source = framebuffer;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (zbuffer[x + y * width] == ZBUFFER_EMPTY)
                ascii_source.set(x, y, {});

    if (headless && mode != DisplayMode::Normal && mode != DisplayMode::Depth)
    {
        const auto ascii = render_ascii(ascii_source, columns, ascii_color(mode));
        if (!ascii.write_tga_file("output/" + std::string(mode_name(mode)) + ".tga"))
            return 1;
    }
#ifdef TINYRENDERER_VIEWER
    if (!headless)
        return show_window(framebuffer, zbuffer_tga, ascii_source, mode, columns);
#endif
    return 0;
}
