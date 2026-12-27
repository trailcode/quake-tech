#pragma once

// HAL: GLFW + WebGPU + Dear ImGui bootstrap shared by tutorial viewers and quake-tech.
// Lesson 01 introduces these entry points; later mains keep lesson glue and call into here.

#include <cstdio>
#include <filesystem>
#include <string>
#include <webgpu/webgpu.h>

struct GLFWwindow;
struct ImGuiIO;

namespace qt
{

namespace hal
{

struct Viewer_platform
{
  WGPUInstance             instance{};
  WGPUDevice               device{};
  WGPUSurface              surface{};
  WGPUQueue                queue{};
  WGPUSurfaceConfiguration surface_config{};
  int                      surface_width  = 1280;
  int                      surface_height = 800;
  int                      depth_width    = 0;
  int                      depth_height   = 0;
  GLFWwindow*              window         = nullptr;
  float                    imgui_scale    = 1.0f;
};

Viewer_platform& viewer_platform();

// GLFW, WebGPU surface, and ImGui (docking, DroidSans). Returns false on failure.
bool viewer_startup(int argc, char** argv, const char* window_title);

// viewer_startup, then bind the GLFW window and Dear ImGui IO. Returns false on failure.
bool viewer_startup_handles(int argc, char** argv, const char* window_title, GLFWwindow*& window, ImGuiIO*& io);

void viewer_shutdown();

void viewer_resize_surface(int width, int height);

struct Viewer_swapchain
{
  WGPUTexture     texture      = nullptr;
  WGPUTextureView texture_view = nullptr;
  int             width        = 0;
  int             height       = 0;
};

enum class Viewer_frame_status
{
  Ok,
  Retry,
  Quit,
};

// Poll GLFW, resize the surface when needed, acquire the swapchain image, start a new ImGui frame.
Viewer_frame_status viewer_frame_begin(Viewer_swapchain& out);

void viewer_release_swapchain(Viewer_swapchain& frame);

void viewer_submit_frame(WGPUCommandBuffer command_buffer);

void viewer_present_frame();

// FPV crosshair at the main viewport center. No-op when the mouse is free.
void viewer_draw_fpv_crosshair(bool mouse_captured);

// Init a lesson Renderer on the viewer device. On failure, print, shut down the renderer and platform.
template <typename Renderer>
bool viewer_start_renderer(Renderer& renderer)
{
  Viewer_platform& plat = viewer_platform();
  if (std::string error; !renderer.init(plat.device, plat.surface_config.format, error))
  {
    std::fprintf(stderr, "Renderer init failed: %s\n", error.c_str());
    renderer.shutdown();
    viewer_shutdown();
    return false;
  }

  return true;
}

// Same as viewer_start_renderer, then create the depth texture at the current surface size.
template <typename Renderer>
bool viewer_start_depth_renderer(Renderer& renderer)
{
  if (!viewer_start_renderer(renderer))
    return false;

  Viewer_platform& plat = viewer_platform();
  if (std::string error;
      !renderer.resize_depth(static_cast<uint32_t>(plat.surface_width), static_cast<uint32_t>(plat.surface_height), error))
  {
    std::fprintf(stderr, "Depth texture failed: %s\n", error.c_str());
    renderer.shutdown();
    viewer_shutdown();
    return false;
  }

  plat.depth_width  = plat.surface_width;
  plat.depth_height = plat.surface_height;
  return true;
}

// Open the viewer, bind window, and init renderer. Lesson 01 has no depth texture.
template <typename Renderer>
bool viewer_start(int argc, char** argv, const char* window_title, Renderer& renderer, GLFWwindow*& window)
{
  if (!viewer_startup(argc, argv, window_title))
    return false;

  window = viewer_platform().window;
  return viewer_start_renderer(renderer);
}

// Open the viewer, bind window and ImGui IO, init renderer, and create the depth texture.
template <typename Renderer>
bool viewer_start_depth(int argc, char** argv, const char* window_title, Renderer& renderer, GLFWwindow*& window,
                        ImGuiIO*& io)
{
  if (!viewer_startup_handles(argc, argv, window_title, window, io))
    return false;

  return viewer_start_depth_renderer(renderer);
}

// Init a View_aux (or the same init/shutdown shape) on the viewer device and surface format.
template <typename ViewAux>
bool viewer_start_aux(ViewAux& aux)
{
  Viewer_platform& plat = viewer_platform();
  if (std::string error; !aux.init(plat.device, plat.surface_config.format, error))
  {
    std::fprintf(stderr, "Aux view init failed: %s\n", error.c_str());
    return false;
  }

  return true;
}

// Recreate the renderer depth target when the swapchain size changed. Surface resize is viewer_frame_begin.
template <typename Renderer>
void viewer_sync_renderer_depth(Renderer& renderer, int width, int height)
{
  Viewer_platform& plat = viewer_platform();
  if (width == plat.depth_width && height == plat.depth_height)
    return;

  std::string error;
  if (renderer.resize_depth(static_cast<uint32_t>(width), static_cast<uint32_t>(height), error))
  {
    plat.depth_width  = width;
    plat.depth_height = height;
    return;
  }

  std::fprintf(stderr, "Depth resize failed: %s\n", error.c_str());
}

#ifndef __EMSCRIPTEN__
std::filesystem::path viewer_exe_directory(int argc, char** argv);

// Executable file stem (`tut04_bsp_node_compiler`, `quake-tech`). Empty when the path cannot be resolved.
std::string viewer_exe_stem(int argc, char** argv);
#endif

} // namespace hal

} // namespace qt
