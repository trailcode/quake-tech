// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 03: tutorial 02's fly camera and test world, plus the split debug view: pick a plane, partition the world
// against it with geom_plane, and see front / back / on-plane pieces in different tints.
// The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <render/camera.h> // lesson 02
#include <ui/nav_cursor.h> // lesson 02
#include <ui/earth_nav.h>  // lesson 02
#include <bsp/pick.h>      // lesson 04
#include <geom/plane.h>
#include <geom/mesh.h> // lesson 02
#include "renderer.h"
#include <platform/wgpu_app.h>
#include <view/viewer_glue.h>

#include <world/test.h> // lesson 02

#include "partition_view.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_wgpu.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <GLFW/glfw3.h>
#include <webgpu/webgpu.h>

#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
#include <webgpu/webgpu_cpp.h>
#endif

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>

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
  if (!platform::viewer_startup(argc, argv, "pvs"))
    return 1;

  GLFWwindow* const window = platform::viewer_platform().window;
  ImGuiIO&          io       = ImGui::GetIO();

  Renderer    renderer;
  std::string render_error;
  if (!renderer.init(platform::viewer_platform().device, platform::viewer_platform().surface_config.format, render_error))
  {
    std::fprintf(stderr, "Renderer init failed: %s\n", render_error.c_str());
    return 1;
  }

  if (!renderer.resize_depth(static_cast<uint32_t>(platform::viewer_platform().surface_width), static_cast<uint32_t>(platform::viewer_platform().surface_height), render_error))
  {
    std::fprintf(stderr, "Depth texture failed: %s\n", render_error.c_str());
    return 1;
  }

  // `build_test_world()` from lesson 02 (<world/test.h>). Split view re-uploads a partitioned, tinted copy when settings change.
  const std::vector<Convex_polygon> world = build_test_world();
  Split_settings                    split;
  Polygon_partition                 partition;
  std::vector<Convex_polygon>       shown = build_shown_polygons(split, world, partition);
  Mesh                              mesh  = build_mesh(shown);
  renderer.set_mesh(mesh);

  // The surface and the depth texture must always be resized together.
  auto resize_all = [&](int width, int height)
  {
    platform::viewer_resize_surface(width, height);
    std::string err;
    if (!renderer.resize_depth(static_cast<uint32_t>(width), static_cast<uint32_t>(height), err))
      std::fprintf(stderr, "Depth resize failed: %s\n", err.c_str());
  };

  Camera       camera;
  Draw_options draw_opts;
  glm::vec4    clear_color(0.12f, 0.14f, 0.18f, 1.0f);
  bool         camera_open    = true;
  bool         render_open    = true;
  bool         show_demo      = false;
  bool         mouse_captured = false;
  bool         esc_was_down   = false;
  double       last_cursor_x  = 0.0;
  double       last_cursor_y  = 0.0;

  ui::Earth_nav_state earth;

  const ui::Earth_pivot_pick_fn earth_pick_pivot = [&](const glm::mat4& view_proj, float mouse_x, float mouse_y,
                                                       glm::vec3& out) -> bool
  {
    if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f)
      return false;

    const float        ndc_x = 2.0f * mouse_x / io.DisplaySize.x - 1.0f;
    const float        ndc_y = 1.0f - 2.0f * mouse_y / io.DisplaySize.y;
    const Bsp_pick_ray ray   = bsp_screen_ray(view_proj, ndc_x, ndc_y);
    const Bsp_pick     pick  = pick_polygon_list(shown, ray);
    if (pick.polygon < 0)
    {
      out = ray.origin + ray.direction * std::max(1.0f, glm::length(earth.orbit_pivot - ray.origin));
      return true;
    }

    out = ray.origin + ray.direction * pick.distance_m;
    return true;
  };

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
    if (width <= 0 || height <= 0)
    {
      ImGui_ImplGlfw_Sleep(10);
      continue;
    }

    if (width != platform::viewer_platform().surface_width || height != platform::viewer_platform().surface_height)
      resize_all(width, height);

    WGPUSurfaceTexture surface_texture;
    wgpuSurfaceGetCurrentTexture(platform::viewer_platform().surface, &surface_texture);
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
        resize_all(width, height);
      continue;
    }

    ImGui_ImplWGPU_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // FPV: double-click the view to capture the mouse, Esc releases it. Free mouse uses Google Earth-style orbit.
    const bool esc_down = glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS;
    if (esc_down && !esc_was_down && mouse_captured)
    {
      glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
      mouse_captured = false;
    }
    esc_was_down = esc_down;

    const float     aspect_input    = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const glm::mat4 view_proj_input = camera.projection(aspect_input) * camera.view();

    // WASD and mouse look only while captured. The Doom / Quake arrow keys work any time ImGui is not typing.
    Camera_input cam_input;
    auto         key_down = [&](int key)
    {
      return glfwGetKey(window, key) == GLFW_PRESS;
    };

    if (mouse_captured)
    {
      // Keep looking even if the cursor clips an ImGui pane (GLFW_CURSOR_DISABLED still reports motion).
      double cx = 0.0, cy = 0.0;
      glfwGetCursorPos(window, &cx, &cy);
      cam_input.look_dx = static_cast<float>(cx - last_cursor_x);
      cam_input.look_dy = static_cast<float>(cy - last_cursor_y);
      last_cursor_x     = cx;
      last_cursor_y     = cy;

      cam_input.move_forward = (key_down(GLFW_KEY_W) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_S) ? 1.0f : 0.0f);
      cam_input.move_right   = (key_down(GLFW_KEY_D) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_A) ? 1.0f : 0.0f);
      cam_input.fast         = key_down(GLFW_KEY_LEFT_SHIFT) || key_down(GLFW_KEY_RIGHT_SHIFT);
    }

    if (!io.WantTextInput)
    {
      // Doom / Quake: Up / Down walk, Left / Right turn, Alt (or , and .) strafe, Page Up / Page Down look, End levels.
      const bool  alt     = key_down(GLFW_KEY_LEFT_ALT) || key_down(GLFW_KEY_RIGHT_ALT);
      const float arrow_x = (key_down(GLFW_KEY_RIGHT) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_LEFT) ? 1.0f : 0.0f);
      if (alt)
        cam_input.move_right += arrow_x;
      else
        cam_input.turn_right = arrow_x;
      cam_input.move_right += (key_down(GLFW_KEY_PERIOD) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_COMMA) ? 1.0f : 0.0f);
      cam_input.move_forward += (key_down(GLFW_KEY_UP) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_DOWN) ? 1.0f : 0.0f);
      cam_input.look_up_key  = (key_down(GLFW_KEY_PAGE_UP) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_PAGE_DOWN) ? 1.0f : 0.0f);
      cam_input.center_pitch = key_down(GLFW_KEY_END);
      cam_input.fast |= key_down(GLFW_KEY_LEFT_SHIFT) || key_down(GLFW_KEY_RIGHT_SHIFT);

      cam_input.move_forward = glm::clamp(cam_input.move_forward, -1.0f, 1.0f);
      cam_input.move_right   = glm::clamp(cam_input.move_right, -1.0f, 1.0f);
    }

    if (ImGui::BeginMainMenuBar())
    {
      if (ImGui::BeginMenu("View"))
      {
        ImGui::MenuItem("Camera", nullptr, &camera_open);
        ImGui::MenuItem("Render", nullptr, &render_open);
        ImGui::MenuItem("ImGui Demo", nullptr, &show_demo);
        ImGui::EndMenu();
      }
      ImGui::EndMainMenuBar();
    }

    if (camera_open)
    {
      ImGui::SetNextWindowPos(ImVec2(12.0f, 34.0f), ImGuiCond_FirstUseEver);
      ImGui::SetNextWindowSize(ImVec2(380.0f, 400.0f), ImGuiCond_FirstUseEver);
      ImGui::Begin("Camera", &camera_open);
      ImGui::Text("Camera: x %.2f  y %.2f  z %.2f m", camera.position.x, camera.position.y, camera.position.z);
      ImGui::Text("Yaw %.1f deg  pitch %.1f deg", glm::degrees(camera.yaw_rad), glm::degrees(camera.pitch_rad));
      {
        int mode = mouse_captured ? 1 : 0;
        if (ImGui::Combo("Camera mode", &mode, "Earth\0FPV\0"))
        {
          if (mode == 1)
          {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            glfwGetCursorPos(window, &last_cursor_x, &last_cursor_y);
            mouse_captured  = true;
            earth.orbit_lmb_down  = false;
            earth.orbit_rmb_down  = false;
            earth.orbit_lmb_moved = false;
          }
          else
          {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            mouse_captured = false;
          }
        }
      }
      ImGui::SliderFloat("Fly speed (m/s)", &camera.move_speed_mps, 0.5f, 30.0f);
      ImGui::SliderFloat("Field of view (deg)", &camera.fov_y_deg, 30.0f, 110.0f);
      ImGui::SliderFloat("Look sensitivity", &camera.look_sensitivity, 0.0005f, 0.01f, "%.4f", ImGuiSliderFlags_Logarithmic);
      ImGui::Text("Orbit pivot: x %.2f  y %.2f  z %.2f m", earth.orbit_pivot.x, earth.orbit_pivot.y,
                  earth.orbit_pivot.z);
      ImGui::Separator();
      ImGui::TextDisabled("%s", mouse_captured
                                    ? "FPV: WASD move, Shift fast, mouse look, Esc or Camera mode -> Earth"
                                    : "Earth: LMB orbit, RMB pan, wheel/W/S zoom; double-click or Camera mode -> FPV");
      ImGui::TextDisabled("Arrows: Up/Down move, Left/Right turn (Alt strafes)");
      ImGui::TextDisabled("PgUp/PgDn look up/down, End levels the view");
      ImGui::End();
    }

    if (render_open)
    {
      ImGui::SetNextWindowPos(ImVec2(12.0f, 446.0f), ImGuiCond_FirstUseEver);
      ImGui::SetNextWindowSize(ImVec2(380.0f, 420.0f), ImGuiCond_FirstUseEver);
      ImGui::Begin("Render", &render_open);
      ImGui::Checkbox("Back-face culling", &draw_opts.back_face_cull);
      ImGui::Checkbox("Edges (wireframe)", &draw_opts.edges);
      ImGui::Checkbox("Headlamp (light at the camera)", &draw_opts.lighting);
      if (draw_opts.lighting)
      {
        ImGui::SliderFloat("Light radius (m)", &draw_opts.light_radius_m, 2.0f, 30.0f);
        ImGui::SliderFloat("Light intensity", &draw_opts.light_intensity, 0.0f, 3.0f);
        ImGui::SliderFloat("Ambient", &draw_opts.ambient, 0.0f, 1.0f);
      }
      ImGui::Checkbox("Grid", &draw_opts.grid);
      if (draw_opts.grid)
        ImGui::SliderFloat("Grid spacing (m)", &draw_opts.grid_spacing_m, 0.25f, 4.0f);
      ImGui::SeparatorText("Sky");
      Sky_options& sky_opts = renderer.sky_options();
      ImGui::Checkbox("Space sky", &sky_opts.enabled);
      if (sky_opts.enabled)
      {
        ImGui::SliderFloat("Star brightness", &sky_opts.star_brightness, 0.0f, 2.0f);
        ImGui::SliderFloat("Nebula", &sky_opts.nebula, 0.0f, 2.0f);
        ImGui::Checkbox("Planet, moon, and sun", &sky_opts.planet);
      }
      ImGui::ColorEdit3("Clear", &clear_color.x);
      ImGui::End();
    }
    renderer.set_clear_color(clear_color);

    ImGui::SetNextWindowPos(ImVec2(406.0f, 34.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("World");
    ImGui::Text("BSP / PVS worlds: CMake + ImGui + WebGPU + GLM");
    ImGui::Text("Average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);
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
        split_changed |= ImGui::Combo("Axis", &split.axis, "X\0Y\0Z\0");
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
      mesh  = build_mesh(shown);
      renderer.set_mesh(mesh);
    }
    ImGui::Separator();
    ImGui::End();

    if (show_demo)
      ImGui::ShowDemoWindow(&show_demo);

    ui::earth_nav_after_imgui(earth, camera, window, view_proj_input, mouse_captured, last_cursor_x, last_cursor_y,
                              earth_pick_pivot);
    if (!io.WantTextInput)
      ui::earth_nav_keyboard_zoom(earth, camera, io, mouse_captured, key_down(GLFW_KEY_W), key_down(GLFW_KEY_S));
    camera.update(io.DeltaTime, cam_input);

    // Earth navigation feedback: an orbit ring while the left button drags, a pan cross for the right button, and a
    // marker where the orbit pivot lands on screen. The OS cursor is hidden while a glyph shows.
    {
      Nav_cursor_kind nav_kind = Nav_cursor_kind::None;
      if (!mouse_captured && earth.orbit_lmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Left))
        nav_kind = Nav_cursor_kind::Orbit;
      else if (!mouse_captured && earth.orbit_rmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Right))
        nav_kind = Nav_cursor_kind::Pan;
      if (nav_kind != Nav_cursor_kind::None)
      {
        const glm::vec4 pivot_clip = view_proj_input * glm::vec4(earth.orbit_pivot, 1.0f);
        if (pivot_clip.w > 1.0e-4f)
        {
          const float inv_w = 1.0f / pivot_clip.w;
          draw_pivot_marker(ImVec2((pivot_clip.x * inv_w * 0.5f + 0.5f) * io.DisplaySize.x,
                                   (0.5f - pivot_clip.y * inv_w * 0.5f) * io.DisplaySize.y));
        }
        draw_nav_cursor(nav_kind, io.MousePos);
      }
    }
    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    if (mouse_captured)
    {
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
    ImGui::Render();

    WGPUTextureViewDescriptor view_desc = {};
    view_desc.format                    = platform::viewer_platform().surface_config.format;
    view_desc.dimension                 = WGPUTextureViewDimension_2D;
    view_desc.mipLevelCount             = WGPU_MIP_LEVEL_COUNT_UNDEFINED;
    view_desc.arrayLayerCount           = WGPU_ARRAY_LAYER_COUNT_UNDEFINED;
    view_desc.aspect                    = WGPUTextureAspect_All;
    WGPUTextureView texture_view        = wgpuTextureCreateView(surface_texture.texture, &view_desc);

    const glm::vec4              cc       = renderer.get_clear_color();
    WGPUCommandEncoderDescriptor enc_desc = {};
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(platform::viewer_platform().device, &enc_desc);

    // Scene pass: color cleared to the clear color, depth cleared to 1.0 (far).
    WGPURenderPassColorAttachment scene_color = {};
    scene_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    scene_color.loadOp                        = WGPULoadOp_Clear;
    scene_color.storeOp                       = WGPUStoreOp_Store;
    scene_color.clearValue                    = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    scene_color.view                          = texture_view;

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

    // UI pass: ImGui's pipeline has no depth state, so it gets its own pass that keeps the scene's color.
    WGPURenderPassColorAttachment ui_color = {};
    ui_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    ui_color.loadOp                        = WGPULoadOp_Load;
    ui_color.storeOp                       = WGPUStoreOp_Store;
    ui_color.view                          = texture_view;

    WGPURenderPassDescriptor ui_desc = {};
    ui_desc.colorAttachmentCount     = 1;
    ui_desc.colorAttachments         = &ui_color;

    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &ui_desc);
    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBufferDescriptor cmd_buffer_desc = {};
    WGPUCommandBuffer           cmd_buffer      = wgpuCommandEncoderFinish(encoder, &cmd_buffer_desc);
    wgpuQueueSubmit(platform::viewer_platform().queue, 1, &cmd_buffer);

#ifndef __EMSCRIPTEN__
    wgpuSurfacePresent(platform::viewer_platform().surface);
#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
    wgpuDeviceTick(platform::viewer_platform().device);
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
  platform::viewer_shutdown();
  return 0;
}
