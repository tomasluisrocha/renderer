#include "output/window.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <GLFW/glfw3.h>
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    struct Viewer
    {
        DisplayMode mode;
        int columns;
        bool dirty = true;
        bool save = false;
    };

    void key_callback(GLFWwindow *window, int key, int, int action, int)
    {
        if (action != GLFW_PRESS && action != GLFW_REPEAT)
            return;
        auto &viewer = *static_cast<Viewer *>(glfwGetWindowUserPointer(window));
        if (action == GLFW_PRESS)
        {
            if (key == GLFW_KEY_ESCAPE)
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            else if (key >= GLFW_KEY_1 && key <= GLFW_KEY_5)
            {
                viewer.mode = static_cast<DisplayMode>(key - GLFW_KEY_1);
                viewer.dirty = true;
            }
            else if (key == GLFW_KEY_S)
                viewer.save = true;
        }
        if (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD ||
            key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT)
        {
            const int delta = (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD) ? 20 : -20;
            viewer.columns = std::clamp(viewer.columns + delta, 20, 400);
            if (viewer.mode != DisplayMode::Normal && viewer.mode != DisplayMode::Depth)
                viewer.dirty = true;
        }
    }

    // Use OpenGL 1.1-compatible calls to keep presentation simple and avoid
    // an additional function loader. The 3D rendering is still entirely CPU-side.
    void upload(GLuint texture, const TGAImage &image)
    {
        std::vector<unsigned char> pixels;
        pixels.reserve(static_cast<std::size_t>(image.width()) * image.height() * 3);
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
            {
                const auto color = image.get(x,y);
                for (int c : {2,1,0})
                    pixels.push_back(color[color.bytespp == 1 ? 0 : c]);
            }

        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, image.width(), image.height(),
                     0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    }

    void present(GLFWwindow *window, GLuint texture, const TGAImage &image)
    {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w <= 0 || h <= 0)
            return;

        glViewport(0,0,w,h);
        glClearColor(0.06f,0.06f,0.06f,1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        // Letterbox rather than stretching non-square images or glyph cells.
        const double scale = std::min(static_cast<double>(w) / image.width(),
                                      static_cast<double>(h) / image.height());
        const int dw = std::max(1, static_cast<int>(image.width() * scale));
        const int dh = std::max(1, static_cast<int>(image.height() * scale));
        glViewport((w-dw)/2, (h-dh)/2, dw, dh);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texture);
        glColor3f(1,1,1);
        glBegin(GL_QUADS);
        glTexCoord2f(0,0); glVertex2f(-1,-1);
        glTexCoord2f(1,0); glVertex2f( 1,-1);
        glTexCoord2f(1,1); glVertex2f( 1, 1);
        glTexCoord2f(0,1); glVertex2f(-1, 1);
        glEnd();
        glDisable(GL_TEXTURE_2D);
        glfwSwapBuffers(window);
    }
}

int show_window(const TGAImage &framebuffer, const TGAImage &depth,
                const TGAImage &ascii_source, DisplayMode mode, int columns)
{
    glfwSetErrorCallback([](int, const char *description) {
        std::cerr << "GLFW: " << description << '\n';
    });
    if (!glfwInit())
        return 1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    GLFWwindow *window = glfwCreateWindow(1000, 1000, "tinyrenderer", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    Viewer viewer{mode, columns};
    glfwSetWindowUserPointer(window, &viewer);
    glfwSetKeyCallback(window, key_callback);

    GLuint texture = 0;
    glGenTextures(1, &texture);
    TGAImage ascii;
    const TGAImage *current = &framebuffer;

    std::cout << "1 Normal | 2 Depth | 3 ASCII | 4 ASCII 256 | 5 ASCII RGB\n"
                 "+/- ASCII columns | S Save current image | Esc Exit\n";
    while (!glfwWindowShouldClose(window))
    {
        if (viewer.dirty)
        {
            if (viewer.mode == DisplayMode::Normal)
                current = &framebuffer;
            else if (viewer.mode == DisplayMode::Depth)
                current = &depth;
            else
            {
                ascii = render_ascii(ascii_source, viewer.columns, ascii_color(viewer.mode));
                current = &ascii;
            }
            upload(texture, *current);
            std::string title = "tinyrenderer | " + std::string(mode_name(viewer.mode));
            if (current == &ascii)
                title += " | " + std::to_string(viewer.columns) + " columns";
            title += " | 1-5 modes, +/- density, S save";
            glfwSetWindowTitle(window, title.c_str());
            viewer.dirty = false;
        }
        if (viewer.save)
        {
            const std::string path = "output/" + std::string(mode_name(viewer.mode)) + ".tga";
            if (current->write_tga_file(path))
                std::cout << "Saved " << path << '\n';
            else
                std::cerr << "Could not save " << path << '\n';
            viewer.save = false;
        }
        present(window, texture, *current);
        // The frame is static: wait for input, repaint, or resize events.
        if (!glfwWindowShouldClose(window))
            glfwWaitEvents();
    }
    glDeleteTextures(1, &texture);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
