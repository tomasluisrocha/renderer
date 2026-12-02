# Software Rasterizer in C++

A CPU software rasterizer written in C++, built by following the [Tiny Renderer](https://haqr.eu/tinyrenderer/) course by Dmitry V. Sokolov. The 3D rendering pipeline runs entirely on the CPU; GLFW and OpenGL are used only to display the finished image in an optional window.

| Phong shading | Depth buffer |
| --- | --- |
| ![Phong-shaded framebuffer](render/normal.jpg) | ![Grayscale depth buffer](render/depth.jpg) |

| Monochrome ASCII | 256-color ASCII | RGB ASCII |
| --- | --- | --- |
| ![Monochrome ASCII](render/ascii.jpg) | ![256-color ASCII](render/ascii256.jpg) | ![RGB ASCII](render/asciirgb.jpg) |

## Features

- **Mesh Processing & OBJ Loader**: Parses OBJ models with vertices, normals, texture coordinates, and triangulated faces, and loads the model's texture maps automatically (see [Textures](#textures)).
- **Linear Algebra Library**: Custom vector and matrix math classes supporting arbitrary dimensions, matrix multiplication, determinants, and inverse-transpose calculation for 3×3 matrices.
- **Transformation Pipeline**: Complete camera look-at positioning (`ModelView`), perspective projection (`Perspective`), and viewport mapping (`Viewport`).
- **Triangle Rasterization**: Barycentric coordinate evaluation with bounding-box clipping and backface culling.
- **Z-Buffering**: Per-pixel depth interpolation and depth testing for accurate hidden-surface removal.
- **Shading & Lighting**:
  - Programmable shader interface (`IShader`) with vertex and fragment stages.
  - Full Phong reflection model combining ambient, diffuse, and specular light components.
  - Texture mapping with a diffuse color map, a normal map for per-pixel normals, and a specular map that controls how shiny each part of the surface is.
  - Alpha cutout: fragments from transparent texels are discarded, so meshes such as an eye's cornea don't cover what is behind them.
- **Performance**: Multi-threaded pixel rasterization using OpenMP when available.
- **Output Visualization**: Color framebuffer and normalized grayscale depth buffer exported as TGA images, with an optional GLFW/OpenGL viewer.
- **ASCII Rendering**: CPU-side conversion of the framebuffer into monochrome, indexed 256-color, or RGB ASCII art, with configurable character density and runtime mode switching.

## Project Structure

```text
src/
    main.cpp            Scene setup, shaders and command-line interface
    geometry.h          Vector and matrix mathematics
    rasterizer.h/.cpp   Triangle rasterization and depth testing
    model.h/.cpp        OBJ and texture loading
    tgaimage.h/.cpp     Image storage and TGA file handling
    output/             ASCII conversion and GLFW/OpenGL viewer
obj/                    Model and texture assets
render/                 README preview images
output/                 Generated TGA images
build/                  CMake build files
```

## Build and Run

Requires CMake 3.16 or later and a C++20 compiler. OpenMP is used when available. The windowed build also requires OpenGL and GLFW 3.3 or later; CMake attempts to fetch GLFW 3.4 if a local installation is not found.

Run the following commands from the repository root. Choose the instructions for your CMake generator.

### Linux / Ninja (single-config)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/tinyrenderer path/to/model.obj
```

On Windows with MSYS2 UCRT64, GLFW can be installed with:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-glfw
```

Use the same Ninja build commands on Windows, but run `./build/tinyrenderer.exe` instead.

### Windows / Visual Studio (multi-config)

With the Visual Studio generator selected (typically the default on Windows):

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
.\build\Release\tinyrenderer.exe path/to/model.obj
```

Visual Studio selects the configuration at build time through `--config`, rather than at configure time through `CMAKE_BUILD_TYPE`. For a Debug build, use `--config Debug`; the executable will be in `build/Debug/`.

Use a separate build directory when changing generators, or remove the old build directory before reconfiguring.

The remaining command-line examples use the single-config executable path. On Windows, use `./build/tinyrenderer.exe` for Ninja or `./build/Release/tinyrenderer.exe` for Visual Studio Release builds.

The shaded framebuffer is saved to `output/framebuffer.tga` and the visualized depth buffer to `output/zbuffer.tga`. The output directory is created automatically.

Several OBJ files can be passed at once. They are drawn into the same image and depth buffer, which is how a head and its separate eye meshes are rendered together:

```bash
./build/tinyrenderer path/to/head.obj path/to/eye.obj
```

The loader expects triangulated OBJ files whose faces use the `v/vt/vn` form (vertex, texture coordinate and normal indices). Supply your own model assets and the corresponding textures.

### Headless Rendering

To export images without opening a window:

```bash
./build/tinyrenderer --headless path/to/model.obj
```

To build without GLFW or OpenGL dependencies, use a separate build directory:

**Ninja:**

```bash
cmake -S . -B build/headless -G Ninja -DCMAKE_BUILD_TYPE=Release -DTINYRENDERER_VIEWER=OFF
cmake --build build/headless --parallel
./build/headless/tinyrenderer path/to/model.obj
```

**Visual Studio:**

```powershell
cmake -S . -B build/headless -DTINYRENDERER_VIEWER=OFF
cmake --build build/headless --config Release --parallel
.\build\headless\Release\tinyrenderer.exe path/to/model.obj
```

## Display Modes

The scene is rasterized once at startup. The viewer displays the resulting framebuffer or one of its derived representations. Switching display modes does not rerasterize the scene.

| Key | Display mode | Command-line value |
| --- | --- | --- |
| `1` | Phong-shaded framebuffer | `normal` |
| `2` | Depth buffer | `depth` |
| `3` | Monochrome ASCII | `ascii` |
| `4` | 256-color ASCII | `ascii256` |
| `5` | RGB ASCII | `asciirgb` |
| `+` / `-` | Increase / decrease ASCII columns | |
| `S` | Save current display mode to `output/` | |
| `Esc` | Close the viewer | |

The initial display mode and ASCII resolution can also be selected from the command line:

```bash
./build/tinyrenderer --mode ascii256 --columns 200 path/to/model.obj
```

Use `--headless` with an ASCII mode to additionally export the selected ASCII image without opening the viewer. The default ASCII resolution is 120 columns, adjustable between 20 and 400.

### ASCII Rendering

ASCII rendering is a post-processing step applied to the shaded framebuffer:

1. Divide the framebuffer into rectangular character cells and average their pixel colors.
2. Calculate the brightness of each cell from its RGB components.
3. Select a character using a 256-entry brightness lookup table, generated at compile time from the measured pixel coverage of 95 printable ASCII bitmap glyphs.
4. Draw the glyph into a separate CPU-side image using monochrome, a 256-color palette, or full RGB foreground colors.

The bitmap glyphs use 5×7 pixels in 6×8 character cells. The converter accounts for the cell aspect ratio to preserve the proportions of the original render. Background pixels are identified using the depth buffer and made black in ASCII mode.

All ASCII conversion takes place on the CPU. OpenGL only displays the finished image, and no terminal or external font library is required.

## Textures

For a model `path/name.obj`, the loader looks next to the OBJ for three TGA files. Each name is built by dropping the `.obj` extension and appending a suffix:

| File | Suffix | Used for |
|---|---|---|
| `path/name_diffuse.tga` | `_diffuse.tga` | Base surface color |
| `path/name_nm.tga` | `_nm.tga` | Normal map: RGB channels are the XYZ components of the normal |
| `path/name_spec.tga` | `_spec.tga` | Specular map: scales the intensity of the highlight (one channel is read) |

For example, `african_head.obj` is rendered with `african_head_diffuse.tga`, `african_head_nm.tga` and `african_head_spec.tga`.

Notes:

- The normal map must be in **object (global) coordinates**. Tangent-space normal maps, such as the course's `_nm_tangent.tga` files, are not supported.
- Uncompressed and RLE-compressed TGA files are both accepted.
- The loader prints a message saying whether each file loaded. All three maps are expected: a missing one leaves that map empty, which gives a black diffuse color and wrong normals, so the model will not render correctly.
- A 32-bit diffuse map is treated as having an alpha channel, and texels with alpha below 128 are discarded. Maps with 24 bits per pixel are always opaque.

## Credits

This project follows the Tiny Renderer course, "Software rendering in 500 lines of bare C++", by Dmitry V. Sokolov: <https://haqr.eu/tinyrenderer/>.

The starting code comes from the course's [repository](https://github.com/ssloy/tinyrenderer): the TGA image class (`tgaimage.h`, `tgaimage.cpp`) and the CMake build configuration. It is included under the course's permissive license, whose notice is kept in `LICENSE-tinyrenderer.txt`.
