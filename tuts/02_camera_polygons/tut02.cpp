// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 02: fly camera through a hardcoded two-room test world (depth buffer, back-face culling, wireframe).
// The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <geom/mesh.h> // lesson 02
#include <hal/wgpu_app.h>
#include <ui/earth_nav.h> // lesson 02
#include <ui/viewer_ui.h> // lesson 02
#include <ui/viewer_world.h>
#include <view/viewer_prefs.h> // Viewer_prefs defaults (lesson 04+ saves these in <exe>.ini)

#include "camera.h"
#include "world_test.h"
#include "renderer.h"
#include "imgui.h"
#include "imgui_impl_wgpu.h"

#include <cmath>
#include <limits>
#include <vector>

#include <GLFW/glfw3.h>
#include <webgpu/webgpu.h>

#include <glm/glm.hpp>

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

struct Pick_ray
{
  glm::vec3 origin{0.0f};
  glm::vec3 direction{0.0f, 0.0f, 1.0f};
};

Pick_ray screen_ray_(const glm::mat4& view_proj, float ndc_x, float ndc_y);
int      pick_polygon_list_(const Convex_polys& polygons, const Pick_ray& ray, float& distance_m);

} // namespace

int main(int argc, char** argv)
{
  Renderer    renderer;
  GLFWwindow* window = nullptr;
  ImGuiIO*    io     = nullptr;
  if (!qt::hal::viewer_start_depth(argc, argv, "Quake Tech Tutorial 02", renderer, window, io))
    return 1;

  Convex_polys   world          = build_test_world(); // This tutorial
  const Mesh     mesh           = build_mesh(world);  // This tutorial
  const uint32_t triangle_count = static_cast<uint32_t>(mesh.triangle_indices.size() / 3);
  renderer.set_mesh(mesh);

  Camera       camera;
  Draw_options draw_opts;
  // SSAO and clear RGB use the same defaults as lesson 04+ (Viewer_prefs). This lesson does not load a settings .ini.
  qt::view::Viewer_prefs prefs;
  glm::vec4              clear_color(prefs.clear_r, prefs.clear_g, prefs.clear_b, 1.0f);
  qt::ui::Viewer_session session;

  qt::ui::Earth_nav_state earth;

  const qt::ui::Earth_pivot_pick_fn earth_pick_pivot = [&](const glm::mat4& view_proj, float mouse_x, float mouse_y,
                                                           glm::vec3& out) -> bool
  {
    float ndc_x = 0.0f;
    float ndc_y = 0.0f;
    if (!qt::ui::earth_mouse_ndc(*io, mouse_x, mouse_y, ndc_x, ndc_y))
      return false;

    const Pick_ray ray        = screen_ray_(view_proj, ndc_x, ndc_y);
    float          distance_m = 0.0f;
    const int      hit        = pick_polygon_list_(world, ray, distance_m);
    return qt::ui::earth_pivot_from_hit(ray.origin, ray.direction, hit >= 0, distance_m, earth.orbit_pivot, out);
  };

#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_BEGIN
#else
  while (!glfwWindowShouldClose(window))
#endif
  {
    qt::hal::Viewer_swapchain          swapchain;
    const qt::hal::Viewer_frame_status frame_status = qt::hal::viewer_frame_begin(swapchain);
    if (frame_status == qt::hal::Viewer_frame_status::Quit)
      break;

    if (frame_status == qt::hal::Viewer_frame_status::Retry)
      continue;

    const int width  = swapchain.width;
    const int height = swapchain.height;
    qt::hal::viewer_sync_renderer_depth(renderer, width, height);

    qt::ui::viewer_release_fpv_on_esc(window, session.mouse_captured, session.esc_was_down);

    const float aspect_input = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

    const Camera_input cam_input = qt::ui::viewer_read_camera_input<Camera_input>(window, *io, session.mouse_captured,
                                                                                  session.last_cursor_x, session.last_cursor_y);

    qt::ui::Viewer_menu menu;
    menu.camera_open = &session.camera_open;
    menu.render_open = &session.render_open;
    menu.show_demo   = &session.show_demo;
    qt::ui::viewer_draw_main_menu(menu);

    qt::ui::viewer_draw_camera_panel(session.camera_open, camera, earth, window, session.mouse_captured, session.last_cursor_x,
                                     session.last_cursor_y, {});

    qt::ui::Viewer_ssao_panel ssao_panel;
    ssao_panel.enabled  = &prefs.ssao;
    ssao_panel.radius_m = &prefs.ssao_radius_m;
    ssao_panel.bias_m   = &prefs.ssao_bias_m;
    ssao_panel.strength = &prefs.ssao_strength;
    qt::ui::viewer_draw_render_panel(session.render_open, draw_opts, renderer, clear_color, &ssao_panel);

    qt::ui::viewer_begin_world_window(*io);
    ImGui::Separator();
    qt::ui::viewer_world_mesh_counts(world.size(), triangle_count);
    ImGui::Separator();
    ImGui::End();

    if (session.show_demo)
      ImGui::ShowDemoWindow(&session.show_demo);

    qt::ui::viewer_apply_earth_and_camera(earth, camera, window, aspect_input, session.mouse_captured, session.last_cursor_x,
                                          session.last_cursor_y, earth_pick_pivot, *io, cam_input);

    qt::ui::earth_nav_draw_feedback(earth, camera, aspect_input, session.mouse_captured);

    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    qt::hal::viewer_draw_fpv_crosshair(session.mouse_captured);
    ImGui::Render();

    const glm::vec4              cc       = renderer.get_clear_color();
    WGPUCommandEncoderDescriptor enc_desc = {};
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(qt::hal::viewer_platform().device, &enc_desc);

    // Scene pass: color cleared to the clear color, depth cleared to 1.0 (far).
    WGPURenderPassColorAttachment scene_color = {};
    scene_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    scene_color.loadOp                        = WGPULoadOp_Clear;
    scene_color.storeOp                       = WGPUStoreOp_Store;
    scene_color.clearValue                    = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    scene_color.view                          = renderer.scene_color_view();

    // Stencil fields stay zero (Undefined): the depth format has no stencil.
    WGPURenderPassDepthStencilAttachment scene_depth = {};
    scene_depth.view                                 = renderer.depth_view();
    scene_depth.depthLoadOp                          = WGPULoadOp_Clear;
    scene_depth.depthStoreOp                         = WGPUStoreOp_Store;
    scene_depth.depthClearValue                      = 1.0f;
    scene_depth.depthReadOnly                        = false;

    WGPURenderPassDescriptor scene_desc = {};
    scene_desc.colorAttachmentCount     = 1;
    scene_desc.colorAttachments         = &scene_color;
    scene_desc.depthStencilAttachment   = &scene_depth;

    WGPURenderPassEncoder scene_pass = wgpuCommandEncoderBeginRenderPass(encoder, &scene_desc);

    const float     aspect    = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const glm::mat4 view_proj = camera.projection(aspect) * camera.view();
    renderer.draw_sky(scene_pass, view_proj);
    renderer.draw(scene_pass, view_proj, camera.position, draw_opts);
    wgpuRenderPassEncoderEnd(scene_pass);
    wgpuRenderPassEncoderRelease(scene_pass);
    if (renderer.scene_color_view() && renderer.depth_view())
    {
      Ssao_options ssao_opts;
      ssao_opts.enabled  = prefs.ssao;
      ssao_opts.radius_m = prefs.ssao_radius_m;
      ssao_opts.bias_m   = prefs.ssao_bias_m;
      ssao_opts.strength = prefs.ssao_strength;
      renderer.resolve_scene(encoder, swapchain.texture_view, view_proj, camera.position, ssao_opts);
    }

    // UI pass: ImGui's pipeline has no depth state, so it gets its own pass that keeps the scene's color.
    WGPURenderPassColorAttachment ui_color = {};
    ui_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    ui_color.loadOp     = (renderer.scene_color_view() && renderer.depth_view()) ? WGPULoadOp_Load : WGPULoadOp_Clear;
    ui_color.storeOp    = WGPUStoreOp_Store;
    ui_color.clearValue = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    ui_color.view       = swapchain.texture_view;

    WGPURenderPassDescriptor ui_desc = {};
    ui_desc.colorAttachmentCount     = 1;
    ui_desc.colorAttachments         = &ui_color;

    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &ui_desc);
    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBufferDescriptor cmd_buffer_desc = {};
    WGPUCommandBuffer           cmd_buffer      = wgpuCommandEncoderFinish(encoder, &cmd_buffer_desc);

    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);

    qt::hal::viewer_submit_frame(cmd_buffer);
    qt::hal::viewer_present_frame();
    qt::hal::viewer_release_swapchain(swapchain);
  }
#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_END;
#endif

  renderer.shutdown();
  qt::hal::viewer_shutdown();
  return 0;
}

namespace
{

Pick_ray screen_ray_(const glm::mat4& view_proj, float ndc_x, float ndc_y)
{
  const glm::mat4 inverse = glm::inverse(view_proj);
  const glm::vec4 near_h  = inverse * glm::vec4(ndc_x, ndc_y, 0.0f, 1.0f);
  const glm::vec4 far_h   = inverse * glm::vec4(ndc_x, ndc_y, 1.0f, 1.0f);
  const glm::vec3 near_p  = glm::vec3(near_h) / near_h.w;
  const glm::vec3 far_p   = glm::vec3(far_h) / far_h.w;

  Pick_ray ray;
  ray.origin    = near_p;
  ray.direction = glm::normalize(far_p - near_p);
  return ray;
}

bool polygon_contains_point_(const Convex_poly& polygon, const glm::vec3& point)
{
  const glm::vec3 n = polygon.normal();
  for (size_t i = 0; i < polygon.vertices.size(); ++i)
  {
    const glm::vec3& a = polygon.vertices[i];
    const glm::vec3& b = polygon.vertices[(i + 1) % polygon.vertices.size()];
    if (glm::dot(glm::cross(b - a, point - a), n) < -1.0e-4f)
      return false;
  }
  return true;
}

// Nearest front-facing polygon the ray hits. Returns -1 when nothing is hit.
int pick_polygon_list_(const Convex_polys& polygons, const Pick_ray& ray, float& distance_m)
{
  int   best   = -1;
  float best_t = std::numeric_limits<float>::max();
  for (size_t i = 0; i < polygons.size(); ++i)
  {
    const Convex_poly& polygon = polygons[i];
    const glm::vec3    normal  = polygon.normal();
    const float        facing  = glm::dot(normal, ray.direction);
    if (facing >= -1.0e-6f)
      continue;

    const float t = (glm::dot(normal, polygon.vertices[0]) - glm::dot(normal, ray.origin)) / facing;
    if (t < 0.0f || t >= best_t)
      continue;

    if (!polygon_contains_point_(polygon, ray.origin + t * ray.direction))
      continue;

    best_t = t;
    best   = static_cast<int>(i);
  }

  distance_m = best_t;
  return best;
}

} // namespace
