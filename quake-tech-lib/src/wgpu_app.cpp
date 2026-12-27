// GLFW + WebGPU + ImGui HAL (extracted from lesson 01 scaffold).

#include <hal/wgpu_app.h>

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

#ifndef __EMSCRIPTEN__
#if defined(__linux__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
#define GLFW_HAS_X11_OR_WAYLAND 1
#else
#define GLFW_HAS_X11_OR_WAYLAND 0
#endif
#ifdef _WIN32
#undef APIENTRY
#ifndef GLFW_EXPOSE_NATIVE_WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#endif
#elif defined(__APPLE__)
#ifndef GLFW_EXPOSE_NATIVE_COCOA
#define GLFW_EXPOSE_NATIVE_COCOA
#endif
#elif GLFW_HAS_X11_OR_WAYLAND
#ifndef GLFW_EXPOSE_NATIVE_X11
#define GLFW_EXPOSE_NATIVE_X11
#endif
#ifndef GLFW_EXPOSE_NATIVE_WAYLAND
#if defined(__has_include) && __has_include(<wayland-client.h>)
#define GLFW_EXPOSE_NATIVE_WAYLAND
#endif
#endif
#endif
#include <GLFW/glfw3native.h>
#endif

namespace qt
{

namespace hal
{
namespace
{
Viewer_platform g_plat;

bool init_wgpu_(GLFWwindow* window);
#ifndef __EMSCRIPTEN__
WGPUSurface create_wgpu_surface_(const WGPUInstance& instance, GLFWwindow* window);
std::filesystem::path exe_directory_(int argc, char** argv);
std::string           exe_stem_(int argc, char** argv);
#endif

void glfw_error_callback_(int error, const char* description)
{
  std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

void resize_surface_(int width, int height)
{
  g_plat.surface_config.width = g_plat.surface_width = width;
  g_plat.surface_config.height = g_plat.surface_height = height;
  wgpuSurfaceConfigure(g_plat.surface, &g_plat.surface_config);
}

#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
WGPUAdapter request_adapter_(wgpu::Instance& instance)
{
  wgpu::Adapter               acquired_adapter;
  wgpu::RequestAdapterOptions adapter_options;
  auto on_request_adapter = [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message)
  {
    if (status != wgpu::RequestAdapterStatus::Success)
    {
      std::printf("Failed to get an adapter: %s\n", message.data);
      return;
    }

    acquired_adapter = std::move(adapter);
  };

  wgpu::Future wait_adapter_func{
      instance.RequestAdapter(&adapter_options, wgpu::CallbackMode::WaitAnyOnly, on_request_adapter)};
  wgpu::WaitStatus wait_status_adapter = instance.WaitAny(wait_adapter_func, UINT64_MAX);
  IM_ASSERT(acquired_adapter != nullptr && wait_status_adapter == wgpu::WaitStatus::Success && "Error on Adapter request");
  return acquired_adapter.MoveToCHandle();
}

WGPUDevice request_device_(wgpu::Instance& instance, wgpu::Adapter& adapter)
{
  wgpu::DeviceDescriptor device_desc;
  device_desc.SetDeviceLostCallback(
      wgpu::CallbackMode::AllowSpontaneous,
      [](const wgpu::Device&, wgpu::DeviceLostReason type, wgpu::StringView msg)
      {
        std::fprintf(stderr, "%s error: %s\n", ImGui_ImplWGPU_GetDeviceLostReasonName((WGPUDeviceLostReason)type), msg.data);
      });
  device_desc.SetUncapturedErrorCallback(
      [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView msg)
      { std::fprintf(stderr, "%s error: %s\n", ImGui_ImplWGPU_GetErrorTypeName((WGPUErrorType)type), msg.data); });

  wgpu::Device acquired_device;
  auto         on_request_device = [&](wgpu::RequestDeviceStatus status, wgpu::Device local_device, wgpu::StringView message)
  {
    if (status != wgpu::RequestDeviceStatus::Success)
    {
      std::printf("Failed to get a device: %s\n", message.data);
      return;
    }

    acquired_device = std::move(local_device);
  };

  wgpu::Future     wait_device_func{adapter.RequestDevice(&device_desc, wgpu::CallbackMode::WaitAnyOnly, on_request_device)};
  wgpu::WaitStatus wait_status_device = instance.WaitAny(wait_device_func, UINT64_MAX);
  IM_ASSERT(acquired_device != nullptr && wait_status_device == wgpu::WaitStatus::Success && "Error on Device request");
  return acquired_device.MoveToCHandle();
}
#elif defined(IMGUI_IMPL_WEBGPU_BACKEND_WGPU)
void handle_request_adapter_(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void* userdata1,
                             void* /*userdata2*/)
{
  if (status == WGPURequestAdapterStatus_Success)
    *static_cast<WGPUAdapter*>(userdata1) = adapter;
  else
    std::printf("Request_adapter status=%#.8x message=%.*s\n", status, (int)message.length, message.data);
}

void handle_request_device_(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message, void* userdata1,
                            void* /*userdata2*/)
{
  if (status == WGPURequestDeviceStatus_Success)
    *static_cast<WGPUDevice*>(userdata1) = device;
  else
    std::printf("Request_device status=%#.8x message=%.*s\n", status, (int)message.length, message.data);
}

// wgpu-native v24: WaitAny is unimplemented; drive async ops via ProcessEvents.
WGPUAdapter request_adapter_(WGPUInstance& instance)
{
  WGPURequestAdapterOptions      adapter_options = {};
  WGPUAdapter                    local_adapter   = nullptr;
  WGPURequestAdapterCallbackInfo adapter_cb      = {};
  adapter_cb.mode                                = WGPUCallbackMode_AllowProcessEvents;
  adapter_cb.callback                            = handle_request_adapter_;
  adapter_cb.userdata1                           = &local_adapter;

  wgpuInstanceRequestAdapter(instance, &adapter_options, adapter_cb);
  while (!local_adapter)
    wgpuInstanceProcessEvents(instance);
  return local_adapter;
}

WGPUDevice request_device_(WGPUInstance& instance, WGPUAdapter& adapter)
{
  WGPUDevice                    local_device = nullptr;
  WGPURequestDeviceCallbackInfo device_cb    = {};
  device_cb.mode                             = WGPUCallbackMode_AllowProcessEvents;
  device_cb.callback                         = handle_request_device_;
  device_cb.userdata1                        = &local_device;
  wgpuAdapterRequestDevice(adapter, nullptr, device_cb);
  while (!local_device)
    wgpuInstanceProcessEvents(instance);
  return local_device;
}
#endif

bool init_wgpu_(GLFWwindow* window)
{
  WGPUTextureFormat preferred_fmt = WGPUTextureFormat_Undefined;

#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
  // Dawn / emdawnwebgpu (webgpu-headers with InstanceCapabilities).
  wgpu::InstanceDescriptor instance_desc        = {};
  instance_desc.capabilities.timedWaitAnyEnable = true;
  wgpu::Instance instance                       = wgpu::CreateInstance(&instance_desc);

  wgpu::Adapter adapter = request_adapter_(instance);
  ImGui_ImplWGPU_DebugPrintAdapterInfo(adapter.Get());
  g_plat.device = request_device_(instance, adapter);

#ifdef __EMSCRIPTEN__
  wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvas_desc = {};
  canvas_desc.selector                                        = "#canvas";
  wgpu::SurfaceDescriptor surface_desc                        = {};
  surface_desc.nextInChain                                    = &canvas_desc;
  g_plat.surface                                                   = instance.CreateSurface(&surface_desc).MoveToCHandle();
#else
  g_plat.surface = create_wgpu_surface_(instance.Get(), window);
#endif
  if (!g_plat.surface)
    return false;

  g_plat.instance = instance.MoveToCHandle();

  WGPUSurfaceCapabilities surface_capabilities = {};
  wgpuSurfaceGetCapabilities(g_plat.surface, adapter.Get(), &surface_capabilities);
  preferred_fmt = surface_capabilities.formats[0];

#elif defined(IMGUI_IMPL_WEBGPU_BACKEND_WGPU)
  (void)window;
  // Default instance (wgpu-native: no timed WaitAny).
  g_plat.instance = wgpuCreateInstance(nullptr);

  wgpuSetLogCallback([](WGPULogLevel level, WGPUStringView msg, void*)
                     { std::fprintf(stderr, "%s: %.*s\n", ImGui_ImplWGPU_GetLogLevelName(level), (int)msg.length, msg.data); },
                     nullptr);
  wgpuSetLogLevel(WGPULogLevel_Warn);

  WGPUAdapter adapter = request_adapter_(g_plat.instance);
  ImGui_ImplWGPU_DebugPrintAdapterInfo(adapter);
  g_plat.device = request_device_(g_plat.instance, adapter);

  g_plat.surface = create_wgpu_surface_(g_plat.instance, window);
  if (!g_plat.surface)
    return false;

  WGPUSurfaceCapabilities surface_capabilities = {};
  wgpuSurfaceGetCapabilities(g_plat.surface, adapter, &surface_capabilities);
  preferred_fmt = surface_capabilities.formats[0];
#endif

  g_plat.surface_config.presentMode = WGPUPresentMode_Fifo;
  g_plat.surface_config.alphaMode   = WGPUCompositeAlphaMode_Auto;
  g_plat.surface_config.usage       = WGPUTextureUsage_RenderAttachment;
  g_plat.surface_config.width       = static_cast<uint32_t>(g_plat.surface_width);
  g_plat.surface_config.height      = static_cast<uint32_t>(g_plat.surface_height);
  g_plat.surface_config.device      = g_plat.device;
  g_plat.surface_config.format      = preferred_fmt;

  wgpuSurfaceConfigure(g_plat.surface, &g_plat.surface_config);
  g_plat.queue = wgpuDeviceGetQueue(g_plat.device);
  return true;
}

#ifndef __EMSCRIPTEN__
WGPUSurface create_wgpu_surface_(const WGPUInstance& instance, GLFWwindow* window)
{
  ImGui_ImplWGPU_CreateSurfaceInfo create_info = {};
  create_info.Instance                         = instance;
#if defined(GLFW_EXPOSE_NATIVE_COCOA)
  create_info.System    = "cocoa";
  create_info.RawWindow = (void*)glfwGetCocoaWindow(window);
  return ImGui_ImplWGPU_CreateWGPUSurfaceHelper(&create_info);
#elif defined(GLFW_EXPOSE_NATIVE_WAYLAND)
  if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
  {
    create_info.System     = "wayland";
    create_info.RawDisplay = (void*)glfwGetWaylandDisplay();
    create_info.RawSurface = (void*)glfwGetWaylandWindow(window);
    return ImGui_ImplWGPU_CreateWGPUSurfaceHelper(&create_info);
  }

#elif defined(GLFW_EXPOSE_NATIVE_X11)
  if (glfwGetPlatform() == GLFW_PLATFORM_X11)
  {
    create_info.System     = "x11";
    create_info.RawWindow  = (void*)glfwGetX11Window(window);
    create_info.RawDisplay = (void*)glfwGetX11Display();
    return ImGui_ImplWGPU_CreateWGPUSurfaceHelper(&create_info);
  }

#elif defined(GLFW_EXPOSE_NATIVE_WIN32)
  create_info.System      = "win32";
  create_info.RawWindow   = (void*)glfwGetWin32Window(window);
  create_info.RawInstance = (void*)::GetModuleHandle(nullptr);
  return ImGui_ImplWGPU_CreateWGPUSurfaceHelper(&create_info);
#else
#error "Unsupported WebGPU native platform!"
#endif
  return nullptr;
}

std::filesystem::path exe_module_path_(int argc, char** argv)
{
  try
  {
#if defined(_WIN32)
    wchar_t module_path[MAX_PATH] = {};
    const DWORD n                 = GetModuleFileNameW(nullptr, module_path, MAX_PATH);
    if (n > 0 && n < MAX_PATH)
      return std::filesystem::path(module_path);

#endif
    if (argc > 0 && argv[0] != nullptr)
      return std::filesystem::path(argv[0]);
  }
  catch (...)
  {
  }
  return {};
}

std::filesystem::path exe_directory_(int argc, char** argv)
{
  const std::filesystem::path module_path = exe_module_path_(argc, argv);
  if (module_path.empty())
    return {};

  return module_path.parent_path();
}

std::string exe_stem_(int argc, char** argv)
{
  const std::filesystem::path module_path = exe_module_path_(argc, argv);
  if (module_path.empty())
    return {};

  return module_path.stem().string();
}
#endif

} // namespace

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
    const std::string stem = exe_stem_(argc, argv);
    if (!stem.empty())
      s_imgui_ini = (exe_dir / (stem + ".imgui.ini")).string();
    else
      s_imgui_ini = (exe_dir / "imgui.ini").string();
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

bool viewer_startup_handles(int argc, char** argv, const char* window_title, GLFWwindow*& window, ImGuiIO*& io)
{
  window = nullptr;
  io     = nullptr;
  if (!viewer_startup(argc, argv, window_title))
    return false;

  window = g_plat.window;
  io     = &ImGui::GetIO();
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
  if (width <= 0 || height <= 0)
  {
    ImGui_ImplGlfw_Sleep(10);
    return Viewer_frame_status::Retry;
  }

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

void viewer_draw_fpv_crosshair(bool mouse_captured)
{
  if (!mouse_captured)
    return;

  const ImGuiViewport* vp         = ImGui::GetMainViewport();
  const ImVec2         c          = ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f);
  ImDrawList*          fg         = ImGui::GetForegroundDrawList();
  const float          gap        = 4.0f;
  const float          arm        = 10.0f;
  const ImU32          dark       = IM_COL32(0, 0, 0, 200);
  const ImU32          light      = IM_COL32(255, 255, 255, 230);
  const ImVec2         ends[4][2] = {{ImVec2(c.x - gap - arm, c.y), ImVec2(c.x - gap, c.y)},
                                     {ImVec2(c.x + gap, c.y), ImVec2(c.x + gap + arm, c.y)},
                                     {ImVec2(c.x, c.y - gap - arm), ImVec2(c.x, c.y - gap)},
                                     {ImVec2(c.x, c.y + gap), ImVec2(c.x, c.y + gap + arm)}};
  for (const auto& e : ends)
    fg->AddLine(e[0], e[1], dark, 4.0f);
  for (const auto& e : ends)
    fg->AddLine(e[0], e[1], light, 2.0f);
}

#ifndef __EMSCRIPTEN__
std::filesystem::path viewer_exe_directory(int argc, char** argv)
{
  return exe_directory_(argc, argv);
}

std::string viewer_exe_stem(int argc, char** argv)
{
  return exe_stem_(argc, argv);
}
#endif

} // namespace hal

} // namespace qt
