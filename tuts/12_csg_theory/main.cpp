// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 12: a flat floor and the lesson-12 CSG fixtures (union, intersection, difference).
// The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <render/camera.h> // lesson 02
#include <ui/nav_cursor.h> // lesson 02
#include <ui/earth_nav.h>  // lesson 02
#include <ui/viewer_ui.h> // lesson 02
#include "csg_bool.h"
#include "csg_clip2d.h"
#include "csg_clip_convex.h"
#include "csg_fixture.h"
#include "csg_shape.h"
#include <geom/plane.h> // lesson 03
#include <geom/mesh.h> // lesson 02
#include "renderer.h"
#include <platform/wgpu_app.h>
#include <view/viewer_glue.h>


#include "imgui.h"
#include "imgui_impl_wgpu.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <vector>

#include <GLFW/glfw3.h>
#include <webgpu/webgpu.h>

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

namespace
{

qt::Convex_polygon flat_floor_()
{
  qt::Convex_polygon  poly;
  constexpr float s = 12.0f;
  poly.vertices     = {{-s, -s, 0.0f}, {s, -s, 0.0f}, {s, s, 0.0f}, {-s, s, 0.0f}};
  poly.color        = glm::vec3(0.42f, 0.44f, 0.40f);
  return poly;
}

void placement_bounds_(int pair, Csg_box& a, Csg_box& b)
{
  a = csg_fixture_corner_a();
  b = csg_fixture_corner_b();
  if (pair != 0)
  {
    if (pair == 1)
    {
      a = csg_fixture_aligned_a();
      b = csg_fixture_aligned_b();
    }
    else
    {
      a = csg_fixture_touch_a();
      b = csg_fixture_touch_b();
    }
  }
}

Csg_shape shape_from_ui_(int value)
{
  if (value == 1)
    return Csg_shape::Sphere;
  else if (value == 2)
    return Csg_shape::Cone;
  else if (value == 3)
    return Csg_shape::Tetrahedron;
  else if (value == 4)
    return Csg_shape::Cylinder;
  else
    return Csg_shape::Box;
}

Csg_op op_from_ui_(int value)
{
  if (value == 1)
    return Csg_op::Intersection;
  else if (value == 2)
    return Csg_op::Difference;
  else
    return Csg_op::Union;
}

qt::Mesh csg_scene_mesh_(int shape_a, int shape_b, int pair, int op, bool show, size_t& frag_count, float& volume, float& area,
                     float& clip_m)
{
  Csg_box a_box;
  Csg_box b_box;
  placement_bounds_(pair, a_box, b_box);

  const std::vector<qt::Convex_polygon> faces_a = csg_shape_faces(shape_from_ui_(shape_a), a_box.min, a_box.max);
  const std::vector<qt::Convex_polygon> faces_b = csg_shape_faces(shape_from_ui_(shape_b), b_box.min, b_box.max);
  const std::vector<Csg_fragment>   frags   = csg_clip_convex(op_from_ui_(op), faces_a, faces_b);
  frag_count                                = frags.size();
  volume                                    = csg_fragments_volume(frags);
  area                                      = csg_fragments_area(frags);

  const std::vector<qt::Plane>    square = csg_square2d_planes(glm::vec2(0.0f, 0.0f), glm::vec2(2.0f, 2.0f));
  const Csg_seg2              probe{{-1.0f, 1.0f}, {3.0f, 1.0f}};
  const std::vector<Csg_seg2> inside = csg_clip_segment_inside(square, probe);
  if (inside.empty())
    clip_m = 0.0f;
  else
    clip_m = csg_seg2_length(inside[0]);
  (void)csg_clip_segment_outside(square, probe);

  std::vector<qt::Convex_polygon> polys;
  polys.push_back(flat_floor_());
  if (show)
  {
    for (const Csg_fragment& frag : frags)
    {
      qt::Convex_polygon poly = frag.polygon;
      if (frag.flipped)
        poly.color = glm::vec3(1.0f, 0.30f, 0.70f);
      else if (frag.source == Csg_brush_id::B)
        poly.color = glm::vec3(1.0f, 0.55f, 0.15f);
      else
        poly.color = glm::vec3(0.25f, 0.55f, 1.00f);
      for (glm::vec3& v : poly.vertices)
        v.z += 0.01f;
      polys.push_back(poly);
    }
  }
  return qt::build_mesh(polys);
}

} // namespace

int main(int argc, char** argv)
{
  if (!qt::platform::viewer_startup(argc, argv, "pvs"))
    return 1;

  GLFWwindow* const window = qt::platform::viewer_platform().window;
  ImGuiIO&          io       = ImGui::GetIO();

  Renderer renderer;
  if (!qt::platform::viewer_start_depth_renderer(renderer))
    return 1;

  // Flat floor plus the fixture result. Rebuilt when the CSG pair or operation changes.
  bool     csg_show       = true;
  int      csg_shape_a    = 0; // Csg_shape
  int      csg_shape_b    = 0;
  int      csg_pair       = 0; // 0 corner, 1 aligned, 2 touch placement
  int      csg_op         = 0; // 0 union, 1 intersection, 2 difference
  bool     csg_dirty      = true;
  size_t   csg_frag_count = 0;
  float    csg_volume     = 0.0f;
  float    csg_area       = 0.0f;
  float    csg_clip2d_m   = 0.0f;
  uint32_t triangle_count = 0;

  qt::Camera camera;
  camera.position = glm::vec3(8.0f, -6.0f, 4.5f);
  camera.look_at(glm::vec3(1.5f, 1.5f, 1.0f));
  Draw_options draw_opts;
  glm::vec4    clear_color(0.12f, 0.14f, 0.18f, 1.0f);
  bool         camera_open    = true;
  bool         render_open    = true;
  bool         show_demo      = false;
  bool         mouse_captured = false;
  bool         esc_was_down   = false;
  double       last_cursor_x  = 0.0;
  double       last_cursor_y  = 0.0;

  // Free-mouse Google Earth style: orbit/pan around a floor-plane pick; double-click enters FPV.
  qt::ui::Earth_nav_state earth;


  const qt::ui::Earth_pivot_pick_fn earth_pick_pivot = [&](const glm::mat4& view_proj, float mouse_x, float mouse_y, glm::vec3& out) -> bool
  {
    return qt::ui::earth_pick_pivot_z_plane(earth, io, view_proj, mouse_x, mouse_y, out);
  };

#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_BEGIN
#else
  while (!glfwWindowShouldClose(window))
#endif
  {
    qt::platform::Viewer_swapchain swapchain;
    const qt::platform::Viewer_frame_status frame_status = qt::platform::viewer_frame_begin(swapchain);
    if (frame_status == qt::platform::Viewer_frame_status::Quit)
      break;

    if (frame_status == qt::platform::Viewer_frame_status::Retry)
      continue;

    const int width  = swapchain.width;
    const int height = swapchain.height;
    qt::platform::viewer_sync_renderer_depth(renderer, width, height);

    qt::ui::viewer_release_fpv_on_esc(window, mouse_captured, esc_was_down);


    const float aspect_input = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

    const qt::Camera_input cam_input =
        qt::ui::viewer_read_camera_input<qt::Camera_input>(window, io, mouse_captured, last_cursor_x, last_cursor_y);

    qt::ui::Viewer_menu menu;
    menu.camera_open = &camera_open;
    menu.render_open = &render_open;
    menu.show_demo   = &show_demo;
    qt::ui::viewer_draw_main_menu(menu);

    qt::ui::viewer_draw_camera_panel(camera_open, camera, earth, window, mouse_captured, last_cursor_x,
                                   last_cursor_y, {});

    qt::ui::viewer_draw_render_panel(render_open, draw_opts, renderer, clear_color);

    qt::ui::viewer_begin_world_window(io);
    ImGui::Separator();
    ImGui::SeparatorText("CSG");
    if (ImGui::Checkbox("Show CSG result", &csg_show))
      csg_dirty = true;

    if (ImGui::Combo("Object A", &csg_shape_a, "Box\0Sphere\0Cone\0Tetrahedron\0Cylinder\0"))
      csg_dirty = true;

    if (ImGui::Combo("Object B", &csg_shape_b, "Box\0Sphere\0Cone\0Tetrahedron\0Cylinder\0"))
      csg_dirty = true;

    if (ImGui::Combo("Placement", &csg_pair, "Corner overlap\0Aligned overlap\0Touching\0"))
      csg_dirty = true;

    if (ImGui::Combo("CSG operation", &csg_op, "Union\0Intersection\0Difference\0"))
      csg_dirty = true;

    ImGui::Text("Fragments %zu  volume %.2f  area %.2f", csg_frag_count, csg_volume, csg_area);
    ImGui::TextDisabled("Flat floor. A blue, B orange, flipped difference walls magenta.");
    ImGui::TextDisabled("2D clip inside length %.2f m. Lesson 13 replaces the convex clipper with the tree clipper.",
                        csg_clip2d_m);
    ImGui::Text("Triangles: %u", triangle_count);
    ImGui::Separator();
    ImGui::End();

    if (show_demo)
      ImGui::ShowDemoWindow(&show_demo);

    qt::ui::viewer_apply_earth_and_camera(earth, camera, window, aspect_input, mouse_captured, last_cursor_x,
                                          last_cursor_y, earth_pick_pivot, io, cam_input);

    qt::ui::earth_nav_draw_feedback(earth, camera, aspect_input, mouse_captured);

    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    qt::platform::viewer_draw_fpv_crosshair(mouse_captured);

    if (csg_dirty)
    {
      const qt::Mesh mesh = csg_scene_mesh_(csg_shape_a, csg_shape_b, csg_pair, csg_op, csg_show, csg_frag_count, csg_volume,
                                        csg_area, csg_clip2d_m);
      triangle_count  = static_cast<uint32_t>(mesh.triangle_indices.size() / 3);
      renderer.set_mesh(mesh);
      csg_dirty = false;
    }

    ImGui::Render();

    const glm::vec4              cc       = renderer.get_clear_color();
    WGPUCommandEncoderDescriptor enc_desc = {};
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(qt::platform::viewer_platform().device, &enc_desc);

    // Scene pass: color cleared to the clear color, depth cleared to 1.0 (far).
    WGPURenderPassColorAttachment scene_color = {};
    scene_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    scene_color.loadOp                        = WGPULoadOp_Clear;
    scene_color.storeOp                       = WGPUStoreOp_Store;
    scene_color.clearValue                    = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    scene_color.view                          = swapchain.texture_view;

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
    ui_color.view                          = swapchain.texture_view;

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

    qt::platform::viewer_submit_frame(cmd_buffer);
    qt::platform::viewer_present_frame();
    qt::platform::viewer_release_swapchain(swapchain);
  }
#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_END;
#endif

  renderer.shutdown();
  qt::platform::viewer_shutdown();
  return 0;
}
