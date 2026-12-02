# Modified from the Tiny Renderer starting code.
cmake_minimum_required(VERSION 3.18)
project(tinyrenderer LANGUAGES CXX)

get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE AND NOT DEFINED ENV{CMAKE_BUILD_TYPE})
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(iwyu "Run include-what-you-use" OFF)
option(TINYRENDERER_VIEWER "Build the GLFW/OpenGL viewer" ON)
option(TINYRENDERER_FETCH_GLFW "Download GLFW when not installed" ON)

if(iwyu)
    find_program(IWYU_EXE NAMES include-what-you-use REQUIRED)
    set(CMAKE_CXX_INCLUDE_WHAT_YOU_USE ${IWYU_EXE})
endif()

find_package(OpenMP COMPONENTS CXX)

add_executable(tinyrenderer
    src/main.cpp
    src/rasterizer.cpp
    src/model.cpp
    src/tgaimage.cpp
    src/output/ascii.cpp
)

target_include_directories(tinyrenderer PRIVATE src)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU|Intel")
    target_compile_options(tinyrenderer PRIVATE -Wall)
endif()
if(OpenMP_CXX_FOUND)
    target_link_libraries(tinyrenderer PRIVATE OpenMP::OpenMP_CXX)
endif()

if(TINYRENDERER_VIEWER)
    find_package(OpenGL REQUIRED)
    find_package(glfw3 3.3 QUIET)
    if(NOT TARGET glfw AND NOT TARGET glfw3::glfw AND NOT TARGET glfw::glfw)
        if(NOT TINYRENDERER_FETCH_GLFW)
            message(FATAL_ERROR "GLFW not found. Install GLFW or enable TINYRENDERER_FETCH_GLFW.")
        endif()
        include(FetchContent)
        set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            # X11 also works on Wayland desktops via XWayland.
            set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
        endif()
        FetchContent_Declare(glfw
            GIT_REPOSITORY https://github.com/glfw/glfw.git
            GIT_TAG 3.4
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(glfw)
    endif()
    if(TARGET glfw)
        set(GLFW_TARGET glfw)
    elseif(TARGET glfw3::glfw)
        set(GLFW_TARGET glfw3::glfw)
    elseif(TARGET glfw::glfw)
        set(GLFW_TARGET glfw::glfw)
    else()
        message(FATAL_ERROR "No supported GLFW target found")
    endif()
    target_sources(tinyrenderer PRIVATE src/output/window.cpp)
    target_compile_definitions(tinyrenderer PRIVATE TINYRENDERER_VIEWER=1)
    target_link_libraries(tinyrenderer PRIVATE ${GLFW_TARGET} OpenGL::GL)
endif()
