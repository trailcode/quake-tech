#pragma once

// GLFW + WebGPU + Dear ImGui bootstrap shared by tutorial viewers and quake-tech.
// Lesson 01 introduces these entry points; later mains keep lesson glue and call into here.

#include <filesystem>
#include <webgpu/webgpu.h>

struct GLFWwindow;

namespace qt
{

namespace platform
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
  GLFWwindow*              window         = nullptr;
  float                    imgui_scale      = 1.0f;
};

Viewer_platform& viewer_platform();

// GLFW, WebGPU surface, and ImGui (docking, DroidSans). Returns false on failure.
bool viewer_startup(int argc, char** argv, const char* window_title);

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

#ifndef __EMSCRIPTEN__
std::filesystem::path viewer_exe_directory(int argc, char** argv);
#endif

} // namespace platform

} // namespace qt
