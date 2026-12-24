// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 01: scaffold (triangle + ImGui). The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include "renderer.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_wgpu.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>
#include <webgpu/webgpu.h>

#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
#include <webgpu/webgpu_cpp.h>
#endif

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#if defined(_MSC_VER) && (_MSC_VER >= 1900) && !defined(IMGUI_DISABLE_WIN32_FUNCTIONS)
#pragma comment(lib, "legacy_stdio_definitions")
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#include "emscripten/emscripten_mainloop_stub.h"
#endif

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace
{
WGPUInstance             g_instance       = nullptr;
WGPUDevice               g_device         = nullptr;
WGPUSurface              g_surface        = nullptr;
WGPUQueue                g_queue          = nullptr;
WGPUSurfaceConfiguration g_surface_config = {};
int                      g_surface_width  = 1280;
int                      g_surface_height = 800;

void glfw_error_callback_(int error, const char* description);
void resize_surface_(int width, int height);
bool init_wgpu_(GLFWwindow* window);
#ifndef __EMSCRIPTEN__
WGPUSurface create_wgpu_surface_(const WGPUInstance& instance, GLFWwindow* window);
std::filesystem::path exe_directory_(int argc, char** argv);
#endif
} // namespace

int main(int argc, char** argv)
{
  glfwSetErrorCallback(glfw_error_callback_);
  if (!glfwInit())
    return 1;

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  // Start maximized on the primary monitor (native). WASM sizes to the screen but stays windowed:
  // the browser needs a user gesture for real fullscreen.
  // glfwGetVideoMode returns null in the Emscripten GLFW port, so WASM keeps the default size.
  #ifndef __EMSCRIPTEN__
  GLFWmonitor*       monitor = glfwGetPrimaryMonitor();
  const GLFWvidmode* mode    = glfwGetVideoMode(monitor);
  g_surface_width            = mode->width;
  g_surface_height           = mode->height;
  #endif
#ifndef __EMSCRIPTEN__
  glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
  GLFWwindow* window = glfwCreateWindow(g_surface_width, g_surface_height, "pvs", nullptr, nullptr);
#else
  GLFWwindow* window = glfwCreateWindow(g_surface_width, g_surface_height, "pvs", nullptr, nullptr);
#endif
  if (!window)
    return 1;

  float main_scale = 1.0f;

  if (!init_wgpu_(window))
  {
    std::fprintf(stderr, "Failed to initialize WebGPU\n");
    glfwDestroyWindow(window);
    glfwTerminate();
    return 1;
  }

  glfwShowWindow(window);

  // Style / font DPI scale (logical pixels). Do not fold devicePixelRatio into this on
  // Emscripten+contrib.glfw3: DisplaySize is CSS pixels and FramebufferScale already
  // carries DPR (rasterizer density). Multiplying FontScaleDpi by DPR made WASM text larger
  // than native. (The physical-pixel canvas patch in imgui_impl_glfw only applies to
  // -sUSE_GLFW=3 / EMSCRIPTEN_USE_EMBEDDED_GLFW3, not --use-port=contrib.glfw3.)
#ifdef __EMSCRIPTEN__
  main_scale = 1.0f;
#else
  {
    float xscale = 1.0f, yscale = 1.0f;
    glfwGetWindowContentScale(window, &xscale, &yscale);
    main_scale = (xscale > yscale) ? xscale : yscale;
  }
  if (main_scale < 1.0f)
    main_scale = 1.0f;
#endif

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  // Multi-viewport is not supported by imgui_impl_wgpu yet.
#ifndef __EMSCRIPTEN__
  io.ConfigDpiScaleFonts = true;
#endif

  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.ScaleAllSizes(main_scale);
  style.FontScaleDpi = main_scale;

  ImGui_ImplGlfw_InitForOther(window, true);
#ifndef __EMSCRIPTEN__
  // Window positions/sizes live next to the exe (not the CWD).
  static std::string              s_imgui_ini;
  const std::filesystem::path     exe_dir = exe_directory_(argc, argv);
  if (!exe_dir.empty())
  {
    s_imgui_ini    = (exe_dir / "imgui.ini").string();
    io.IniFilename = s_imgui_ini.c_str();
  }
#else
  ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
  io.IniFilename = nullptr;
#endif

  ImGui_ImplWGPU_InitInfo init_info;
  init_info.Device             = g_device;
  init_info.NumFramesInFlight  = 3;
  init_info.RenderTargetFormat = g_surface_config.format;
  init_info.DepthStencilFormat = WGPUTextureFormat_Undefined;
  ImGui_ImplWGPU_Init(&init_info);

  // Same typeface as WASM (DroidSans). Size is logical px; FontScaleDpi handles HiDPI.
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
      std::filesystem::path exe_dir = std::filesystem::path(argv[0]).parent_path();
      if (!exe_dir.empty())
        font_candidates.emplace_back(exe_dir / "DroidSans.ttf");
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
    // Prefer ImGui's embedded scalable sans over the classic ProggyClean bitmap font.
    std::fprintf(stderr, "DroidSans.ttf not found; using ImGui default vector font\n");
    font = io.Fonts->AddFontDefaultVector();
  }

  Renderer    renderer;
  std::string render_error;
  if (!renderer.init(g_device, g_surface_config.format, render_error))
  {
    std::fprintf(stderr, "Renderer init failed: %s\n", render_error.c_str());
    return 1;
  }

  float     rotation_deg = 0.0f;
  glm::vec4 clear_color(0.12f, 0.14f, 0.18f, 1.0f);
  bool      show_demo = false;

#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_BEGIN
#else
  while (!glfwWindowShouldClose(window))
#endif
  {
    glfwPollEvents();
    if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
    {
      ImGui_ImplGlfw_Sleep(10);
      continue;
    }

    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    if (width != g_surface_width || height != g_surface_height)
      resize_surface_(width, height);

    WGPUSurfaceTexture surface_texture;
    wgpuSurfaceGetCurrentTexture(g_surface, &surface_texture);
    if (ImGui_ImplWGPU_IsSurfaceStatusError(surface_texture.status))
    {
      std::fprintf(stderr, "Unrecoverable surface texture status=%#.8x\n", surface_texture.status);
      break;
    }

    if (ImGui_ImplWGPU_IsSurfaceStatusSubOptimal(surface_texture.status))
    {
      if (surface_texture.texture)
        wgpuTextureRelease(surface_texture.texture);

      if (width > 0 && height > 0)
        resize_surface_(width, height);
      continue;
    }

    ImGui_ImplWGPU_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    if (ImGui::BeginMainMenuBar())
    {
      if (ImGui::BeginMenu("View"))
      {
        ImGui::MenuItem("ImGui Demo", nullptr, &show_demo);
        ImGui::EndMenu();
      }
      ImGui::EndMainMenuBar();
    }

    ImGui::Begin("pvs");
    ImGui::Text("BSP / PVS worlds: CMake + ImGui + WebGPU + GLM");
    ImGui::Text("Average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);
    ImGui::SliderFloat("Rotation", &rotation_deg, -180.0f, 180.0f);
    ImGui::ColorEdit3("Clear", &clear_color.x);
    renderer.set_clear_color(clear_color);
    ImGui::End();

    if (show_demo)
      ImGui::ShowDemoWindow(&show_demo);

    ImGui::Render();

    WGPUTextureViewDescriptor view_desc = {};
    view_desc.format                    = g_surface_config.format;
    view_desc.dimension                 = WGPUTextureViewDimension_2D;
    view_desc.mipLevelCount             = WGPU_MIP_LEVEL_COUNT_UNDEFINED;
    view_desc.arrayLayerCount           = WGPU_ARRAY_LAYER_COUNT_UNDEFINED;
    view_desc.aspect                    = WGPUTextureAspect_All;
    WGPUTextureView texture_view        = wgpuTextureCreateView(surface_texture.texture, &view_desc);

    const glm::vec4               cc                = renderer.get_clear_color();
    WGPURenderPassColorAttachment color_attachments = {};
    color_attachments.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    color_attachments.loadOp                        = WGPULoadOp_Clear;
    color_attachments.storeOp                       = WGPUStoreOp_Store;
    color_attachments.clearValue                    = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    color_attachments.view                          = texture_view;

    WGPURenderPassDescriptor render_pass_desc = {};
    render_pass_desc.colorAttachmentCount     = 1;
    render_pass_desc.colorAttachments         = &color_attachments;

    WGPUCommandEncoderDescriptor enc_desc = {};
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(g_device, &enc_desc);
    WGPURenderPassEncoder        pass     = wgpuCommandEncoderBeginRenderPass(encoder, &render_pass_desc);

    const float aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    glm::mat4   model  = glm::rotate(glm::mat4(1.0f), glm::radians(rotation_deg), glm::vec3(0.0f, 0.0f, 1.0f));
    glm::mat4   view   = glm::mat4(1.0f);
    glm::mat4   proj   = glm::ortho(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
    renderer.draw(pass, proj * view * model);

    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBufferDescriptor cmd_buffer_desc = {};
    WGPUCommandBuffer           cmd_buffer      = wgpuCommandEncoderFinish(encoder, &cmd_buffer_desc);
    wgpuQueueSubmit(g_queue, 1, &cmd_buffer);

#ifndef __EMSCRIPTEN__
    wgpuSurfacePresent(g_surface);
#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
    wgpuDeviceTick(g_device);
#endif
#endif

    wgpuTextureViewRelease(texture_view);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);
    wgpuCommandBufferRelease(cmd_buffer);
    if (surface_texture.texture)
      wgpuTextureRelease(surface_texture.texture);
  }
#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_END;
#endif

  renderer.shutdown();
  ImGui_ImplWGPU_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  wgpuSurfaceUnconfigure(g_surface);
  wgpuSurfaceRelease(g_surface);
  wgpuQueueRelease(g_queue);
  wgpuDeviceRelease(g_device);
  wgpuInstanceRelease(g_instance);

  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}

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

namespace
{
void glfw_error_callback_(int error, const char* description)
{
  std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

void resize_surface_(int width, int height)
{
  g_surface_config.width = g_surface_width = width;
  g_surface_config.height = g_surface_height = height;
  wgpuSurfaceConfigure(g_surface, &g_surface_config);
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
  g_device = request_device_(instance, adapter);

#ifdef __EMSCRIPTEN__
  wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvas_desc = {};
  canvas_desc.selector                                        = "#canvas";
  wgpu::SurfaceDescriptor surface_desc                        = {};
  surface_desc.nextInChain                                    = &canvas_desc;
  g_surface                                                   = instance.CreateSurface(&surface_desc).MoveToCHandle();
#else
  g_surface = create_wgpu_surface_(instance.Get(), window);
#endif
  if (!g_surface)
    return false;

  g_instance = instance.MoveToCHandle();

  WGPUSurfaceCapabilities surface_capabilities = {};
  wgpuSurfaceGetCapabilities(g_surface, adapter.Get(), &surface_capabilities);
  preferred_fmt = surface_capabilities.formats[0];

#elif defined(IMGUI_IMPL_WEBGPU_BACKEND_WGPU)
  (void)window;
  // Default instance (wgpu-native: no timed WaitAny).
  g_instance = wgpuCreateInstance(nullptr);

  wgpuSetLogCallback([](WGPULogLevel level, WGPUStringView msg, void*)
                     { std::fprintf(stderr, "%s: %.*s\n", ImGui_ImplWGPU_GetLogLevelName(level), (int)msg.length, msg.data); },
                     nullptr);
  wgpuSetLogLevel(WGPULogLevel_Warn);

  WGPUAdapter adapter = request_adapter_(g_instance);
  ImGui_ImplWGPU_DebugPrintAdapterInfo(adapter);
  g_device = request_device_(g_instance, adapter);

  g_surface = create_wgpu_surface_(g_instance, window);
  if (!g_surface)
    return false;

  WGPUSurfaceCapabilities surface_capabilities = {};
  wgpuSurfaceGetCapabilities(g_surface, adapter, &surface_capabilities);
  preferred_fmt = surface_capabilities.formats[0];
#endif

  g_surface_config.presentMode = WGPUPresentMode_Fifo;
  g_surface_config.alphaMode   = WGPUCompositeAlphaMode_Auto;
  g_surface_config.usage       = WGPUTextureUsage_RenderAttachment;
  g_surface_config.width       = static_cast<uint32_t>(g_surface_width);
  g_surface_config.height      = static_cast<uint32_t>(g_surface_height);
  g_surface_config.device      = g_device;
  g_surface_config.format      = preferred_fmt;

  wgpuSurfaceConfigure(g_surface, &g_surface_config);
  g_queue = wgpuDeviceGetQueue(g_device);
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

std::filesystem::path exe_directory_(int argc, char** argv)
{
  try
  {
#if defined(_WIN32)
    wchar_t module_path[MAX_PATH] = {};
    const DWORD n                 = GetModuleFileNameW(nullptr, module_path, MAX_PATH);
    if (n > 0 && n < MAX_PATH)
      return std::filesystem::path(module_path).parent_path();

#endif
    if (argc > 0 && argv[0] != nullptr)
    {
      const std::filesystem::path path_exe_dir = std::filesystem::path(argv[0]).parent_path();
      if (!path_exe_dir.empty())
        return path_exe_dir;
    }
  }
  catch (...)
  {
  }
  return {};
}
#endif
} // namespace
