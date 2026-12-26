#!/usr/bin/env python3
"""One-off helper to bootstrap quake-tech-lib/src/wgpu_app.cpp from lesson 01."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / "tuts/01_scaffold/tut01.cpp").read_text(encoding="utf-8")
start = src.index("#ifndef __EMSCRIPTEN__\n#if defined(__linux__)")
end = src.rindex("} // namespace\n")
chunk = src[start:end]

header = r'''// GLFW + WebGPU + ImGui platform (extracted from lesson 01 scaffold).

#include <platform/wgpu_app.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_wgpu.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>

#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
#include <webgpu/webgpu_cpp.h>
#endif

#if defined(_MSC_VER) && (_MSC_VER >= 1900) && !defined(IMGUI_DISABLE_WIN32_FUNCTIONS)
#pragma comment(lib, "legacy_stdio_definitions")
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace platform
{
namespace
{
Viewer_platform g_plat;

'''

tail = r'''

Viewer_platform& viewer_platform()
{
  return g_plat;
}

bool viewer_startup(int argc, char** argv, const char* window_title)
{
  glfwSetErrorCallback(glfw_error_callback_);
  if (!glfwInit())
    return false;

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

#ifndef __EMSCRIPTEN__
  GLFWmonitor*       monitor = glfwGetPrimaryMonitor();
  const GLFWvidmode* mode    = glfwGetVideoMode(monitor);
  g_plat.surface_width       = mode->width;
  g_plat.surface_height      = mode->height;
#endif
#ifndef __EMSCRIPTEN__
  glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
  g_plat.window = glfwCreateWindow(g_plat.surface_width, g_plat.surface_height, window_title, nullptr, nullptr);
#else
  g_plat.window = glfwCreateWindow(g_plat.surface_width, g_plat.surface_height, window_title, nullptr, nullptr);
#endif
  if (!g_plat.window)
    return false;

  if (!init_wgpu_(g_plat.window))
  {
    std::fprintf(stderr, "Failed to initialize WebGPU\n");
    glfwDestroyWindow(g_plat.window);
    glfwTerminate();
    return false;
  }

  glfwShowWindow(g_plat.window);

#ifdef __EMSCRIPTEN__
  g_plat.imgui_scale = 1.0f;
#else
  {
    float xscale = 1.0f;
    float yscale = 1.0f;
    glfwGetWindowContentScale(g_plat.window, &xscale, &yscale);
    g_plat.imgui_scale = (xscale > yscale) ? xscale : yscale;
  }
  if (g_plat.imgui_scale < 1.0f)
    g_plat.imgui_scale = 1.0f;
#endif

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#ifndef __EMSCRIPTEN__
  io.ConfigDpiScaleFonts = true;
#endif

  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.ScaleAllSizes(g_plat.imgui_scale);
  style.FontScaleDpi = g_plat.imgui_scale;

  ImGui_ImplGlfw_InitForOther(g_plat.window, true);
#ifndef __EMSCRIPTEN__
  static std::string s_imgui_ini;
  const std::filesystem::path exe_dir = exe_directory_(argc, argv);
  if (!exe_dir.empty())
  {
    s_imgui_ini    = (exe_dir / "imgui.ini").string();
    io.IniFilename = s_imgui_ini.c_str();
  }
#else
  ImGui_ImplGlfw_InstallEmscriptenCallbacks(g_plat.window, "#canvas");
  io.IniFilename = nullptr;
#endif

  ImGui_ImplWGPU_InitInfo init_info;
  init_info.Device             = g_plat.device;
  init_info.NumFramesInFlight  = 3;
  init_info.RenderTargetFormat = g_plat.surface_config.format;
  init_info.DepthStencilFormat = WGPUTextureFormat_Undefined;
  ImGui_ImplWGPU_Init(&init_info);

  constexpr float c_imgui_base_font_size_px = 12.0f;
  ImFont*         font                      = nullptr;
#ifdef __EMSCRIPTEN__
  (void)argc;
  (void)argv;
  font = io.Fonts->AddFontFromFileTTF("/DroidSans.ttf", c_imgui_base_font_size_px);
#else
  std::vector<std::filesystem::path> font_candidates;
  font_candidates.emplace_back("DroidSans.ttf");
#if defined(_WIN32)
  {
    wchar_t module_path[MAX_PATH] = {};
    DWORD   n                     = GetModuleFileNameW(nullptr, module_path, MAX_PATH);
    if (n > 0 && n < MAX_PATH)
      font_candidates.emplace_back(std::filesystem::path(module_path).parent_path() / "DroidSans.ttf");
  }
#endif
  if (argc > 0 && argv[0] != nullptr)
  {
    try
    {
      std::filesystem::path arg_exe_dir = std::filesystem::path(argv[0]).parent_path();
      if (!arg_exe_dir.empty())
        font_candidates.emplace_back(arg_exe_dir / "DroidSans.ttf");
    }
    catch (...)
    {
    }
  }
#ifdef EMGUI_FONT_DIR
  font_candidates.emplace_back(std::filesystem::path(EMGUI_FONT_DIR) / "DroidSans.ttf");
#endif
  font_candidates.emplace_back("third_party/imgui/fonts/DroidSans.ttf");
  font_candidates.emplace_back("../third_party/imgui/fonts/DroidSans.ttf");
  font_candidates.emplace_back("../../third_party/imgui/fonts/DroidSans.ttf");

  for (const auto& candidate : font_candidates)
  {
    try
    {
      if (!std::filesystem::exists(candidate))
        continue;

      font = io.Fonts->AddFontFromFileTTF(candidate.string().c_str(), c_imgui_base_font_size_px);
      if (font)
      {
        std::fprintf(stderr, "Loaded UI font: %s\n", candidate.string().c_str());
        break;
      }
    }
    catch (...)
    {
    }
  }
#endif

  if (!font)
  {
    std::fprintf(stderr, "DroidSans.ttf not found; using ImGui default vector font\n");
    font = io.Fonts->AddFontDefaultVector();
  }

  return true;
}

void viewer_shutdown()
{
  ImGui_ImplWGPU_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  wgpuSurfaceUnconfigure(g_plat.surface);
  wgpuSurfaceRelease(g_plat.surface);
  wgpuQueueRelease(g_plat.queue);
  wgpuDeviceRelease(g_plat.device);
  wgpuInstanceRelease(g_plat.instance);

  if (g_plat.window)
    glfwDestroyWindow(g_plat.window);
  glfwTerminate();
}

void viewer_resize_surface(int width, int height)
{
  resize_surface_(width, height);
}

Viewer_frame_status viewer_frame_begin(Viewer_swapchain& out)
{
  out.texture      = nullptr;
  out.texture_view = nullptr;

  glfwPollEvents();
  if (glfwGetWindowAttrib(g_plat.window, GLFW_ICONIFIED) != 0)
  {
    ImGui_ImplGlfw_Sleep(10);
    return Viewer_frame_status::Retry;
  }

  int width  = 0;
  int height = 0;
  glfwGetFramebufferSize(g_plat.window, &width, &height);
  if (width != g_plat.surface_width || height != g_plat.surface_height)
    resize_surface_(width, height);

  WGPUSurfaceTexture surface_texture;
  wgpuSurfaceGetCurrentTexture(g_plat.surface, &surface_texture);
  if (ImGui_ImplWGPU_IsSurfaceStatusError(surface_texture.status))
  {
    std::fprintf(stderr, "Unrecoverable surface texture status=%#.8x\n", surface_texture.status);
    return Viewer_frame_status::Quit;
  }

  if (ImGui_ImplWGPU_IsSurfaceStatusSubOptimal(surface_texture.status))
  {
    if (surface_texture.texture)
      wgpuTextureRelease(surface_texture.texture);

    if (width > 0 && height > 0)
      resize_surface_(width, height);
    return Viewer_frame_status::Retry;
  }

  out.width     = width;
  out.height    = height;
  out.texture   = surface_texture.texture;

  WGPUTextureViewDescriptor view_desc = {};
  view_desc.format                    = g_plat.surface_config.format;
  view_desc.dimension                 = WGPUTextureViewDimension_2D;
  view_desc.mipLevelCount             = WGPU_MIP_LEVEL_COUNT_UNDEFINED;
  view_desc.arrayLayerCount           = WGPU_ARRAY_LAYER_COUNT_UNDEFINED;
  view_desc.aspect                    = WGPUTextureAspect_All;
  out.texture_view                    = wgpuTextureCreateView(surface_texture.texture, &view_desc);

  ImGui_ImplWGPU_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
  return Viewer_frame_status::Ok;
}

void viewer_release_swapchain(Viewer_swapchain& frame)
{
  if (frame.texture_view)
  {
    wgpuTextureViewRelease(frame.texture_view);
    frame.texture_view = nullptr;
  }
  if (frame.texture)
  {
    wgpuTextureRelease(frame.texture);
    frame.texture = nullptr;
  }
}

void viewer_submit_frame(WGPUCommandBuffer command_buffer)
{
  wgpuQueueSubmit(g_plat.queue, 1, &command_buffer);
  wgpuCommandBufferRelease(command_buffer);
}

void viewer_present_frame()
{
#ifndef __EMSCRIPTEN__
  wgpuSurfacePresent(g_plat.surface);
#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
  wgpuDeviceTick(g_plat.device);
#endif
#endif
}

} // namespace platform
'''

# chunk starts with includes then namespace { - we need namespace { before functions
chunk = "namespace\n{\n" + chunk.split("namespace\n{", 1)[-1]
body = header + chunk + "\n} // namespace\n" + tail
repls = [
    ("g_instance", "g_plat.instance"),
    ("g_device", "g_plat.device"),
    ("g_surface", "g_plat.surface"),
    ("g_queue", "g_plat.queue"),
    ("g_surface_config", "g_plat.surface_config"),
    ("g_surface_width", "g_plat.surface_width"),
    ("g_surface_height", "g_plat.surface_height"),
]
for old, new in repls:
    body = body.replace(old, new)
body = body.replace("g_plat.g_plat", "g_plat")

out_path = ROOT / "quake-tech-lib/src/wgpu_app.cpp"
out_path.write_text(body, encoding="utf-8", newline="\n")
print("wrote", out_path, "bytes", len(body))