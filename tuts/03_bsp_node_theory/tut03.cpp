// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 03: tutorial 02's fly camera and test world, plus the split debug view: pick a plane, partition the world
// against it with geom_plane, and see front / back / on-plane pieces in different tints.
// The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <geom/mesh.h>         // lesson 02
#include <hal/wgpu_app.h>
#include <render/camera.h>     // lesson 02
#include <ui/earth_nav.h>      // lesson 02
#include <ui/earth_pick.h>     // lesson 02
#include <ui/viewer_ui.h>      // lesson 02
#include <view/viewer_glue.h>
#include <world/test.h>        // lesson 02

#include "geom/plane.h"
#include "partition_view.h"
#include "renderer.h"
#include "imgui.h"
#include "imgui_impl_wgpu.h"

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

int main(int argc, char** argv)
{
  Renderer    renderer;
  GLFWwindow* window = nullptr;
  ImGuiIO*    io     = nullptr;
  if (!qt::hal::viewer_start_depth(argc, argv, "Quake Tech Tutorial 03", renderer, window, io))
    return 1;

  Split_settings                        split;
  Polygon_partition                     partition;
  const std::vector<qt::Convex_polygon> world = qt::build_test_world(); // Tutorial 02
  std::vector<qt::Convex_polygon>       shown = build_shown_polygons(split, world, partition); // This tutorial
  qt::Mesh                              mesh  = qt::build_mesh(shown); // Tutorial 02
  renderer.set_mesh(mesh);

  const glm::vec3 c_split_plane_color(0.20f, 0.95f, 0.28f);
  auto upload_split_plane = [&]()
  {
    if (split.enabled)
      renderer.set_overlay_mesh(split_plane_overlay_mesh(split_plane(split, world), world, c_split_plane_color));
    else
      renderer.set_overlay_mesh(qt::Mesh{});
  };

  upload_split_plane();

  const Aabb world_box = polygon_bounds(world);
  const glm::vec3 world_center = world_box.center();

  qt::Camera       camera;
  camera.position = world_center + glm::vec3(-14.0f, -16.0f, 12.0f);
  camera.look_at(world_center);
  Draw_options draw_opts;
  bool         ssao          = true;
  float        ssao_radius_m = 0.55f;
  float        ssao_bias_m   = 0.03f;
  float        ssao_strength = 0.85f;
  draw_opts.light_radius_m = 30.0f;
  glm::vec4    clear_color(0.12f, 0.14f, 0.18f, 1.0f);
  bool         camera_open    = true;
  bool         render_open    = true;
  bool         show_demo      = false;
  bool         mouse_captured = false;
  bool         esc_was_down   = false;
  double       last_cursor_x  = 0.0;
  double       last_cursor_y  = 0.0;

  qt::ui::Earth_nav_state earth;
  earth.orbit_pivot = world_center;

  const qt::ui::Earth_pivot_pick_fn earth_pick_pivot = qt::ui::earth_pick_pivot_polygons_fn(shown, earth, *io);

#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_BEGIN
#else
  while (!glfwWindowShouldClose(window))
#endif
  {
    qt::hal::Viewer_swapchain swapchain;
    const qt::hal::Viewer_frame_status frame_status = qt::hal::viewer_frame_begin(swapchain);
    if (frame_status == qt::hal::Viewer_frame_status::Quit)
      break;

    if (frame_status == qt::hal::Viewer_frame_status::Retry)
      continue;

    const int width  = swapchain.width;
    const int height = swapchain.height;
    qt::hal::viewer_sync_renderer_depth(renderer, width, height);

    qt::ui::viewer_release_fpv_on_esc(window, mouse_captured, esc_was_down);

    const float aspect_input = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

    const qt::Camera_input cam_input =
        qt::ui::viewer_read_camera_input<qt::Camera_input>(window, *io, mouse_captured, last_cursor_x, last_cursor_y);

    qt::ui::Viewer_menu menu;
    menu.camera_open = &camera_open;
    menu.render_open = &render_open;
    menu.show_demo   = &show_demo;
    qt::ui::viewer_draw_main_menu(menu);

    qt::ui::viewer_draw_camera_panel(camera_open, camera, earth, window, mouse_captured, last_cursor_x,
                                   last_cursor_y, {});

    qt::ui::Viewer_ssao_panel ssao_panel;
    ssao_panel.enabled  = &ssao;
    ssao_panel.radius_m = &ssao_radius_m;
    ssao_panel.bias_m   = &ssao_bias_m;
    ssao_panel.strength = &ssao_strength;
    qt::ui::viewer_draw_render_panel(render_open, draw_opts, renderer, clear_color, &ssao_panel);

    qt::ui::viewer_begin_world_window(*io);
    ImGui::Separator();
    ImGui::Text("Polygons: %zu  Triangles: %zu", shown.size(), mesh.triangle_indices.size() / 3);
    ImGui::Separator();

    // Split view: classify every polygon against a plane; spanning polygons are cut by split_polygon.
    bool split_changed = ImGui::Checkbox("Split world by a plane", &split.enabled);
    if (split.enabled)
    {
      split_changed |= ImGui::Checkbox("Plane of polygon N", &split.use_polygon_plane);
      if (split.use_polygon_plane)
        split_changed |= ImGui::SliderInt("Polygon N", &split.polygon_index, 0, static_cast<int>(world.size()) - 1);
      else
      {
        split_changed |= ImGui::Combo("Plane", &split.plane, "X\0Y\0Z\0" "35 deg on all axes\0");
        split_changed |= ImGui::SliderFloat("Offset (m)", &split.offset, 0.0f, 12.0f);
      }
      split_changed |= ImGui::Checkbox("Flip plane", &split.flip);
      ImGui::Text("front %zu  back %zu  on %zu  (%zu split)", partition.front.size(), partition.back.size(),
                  partition.on.size(), partition.split_count);
      ImGui::TextDisabled("blue = front, orange = back, white = on the plane");
    }

    if (split_changed)
    {
      shown = build_shown_polygons(split, world, partition);
      mesh  = qt::build_mesh(shown);
      renderer.set_mesh(mesh);
      upload_split_plane();
    }
    ImGui::Separator();
    ImGui::End();

    if (show_demo)
      ImGui::ShowDemoWindow(&show_demo);

    qt::ui::viewer_apply_earth_and_camera(earth, camera, window, aspect_input, mouse_captured, last_cursor_x,
                                          last_cursor_y, earth_pick_pivot, *io, cam_input);

    qt::ui::earth_nav_draw_feedback(earth, camera, aspect_input, mouse_captured);

    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    qt::hal::viewer_draw_fpv_crosshair(mouse_captured);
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
    renderer.draw_overlay(scene_pass, view_proj, camera.position, draw_opts);
    wgpuRenderPassEncoderEnd(scene_pass);
    wgpuRenderPassEncoderRelease(scene_pass);
    if (renderer.scene_color_view() && renderer.depth_view())
    {
      Ssao_options ssao_opts;
      ssao_opts.enabled  = ssao;
      ssao_opts.radius_m = ssao_radius_m;
      ssao_opts.bias_m   = ssao_bias_m;
      ssao_opts.strength = ssao_strength;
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
