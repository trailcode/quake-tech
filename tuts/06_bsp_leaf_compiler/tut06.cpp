// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 06: leaf-tree types (bsp_leaf_tree), the PVS run-length codec (pvs_encode_rle), and the solid leaf
// compiler (bsp_compile_leaf). The viewer draws the leaf tree by default: one draw per leaf with the depth test on,
// no sorting. Collision and line of sight use the leaf tree. The node tree (lesson 04) is still compiled and shown
// as the oracle, with its painter's order and BSP tree window.
// The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <bsp/compile_node.h> // lesson 04
#include <bsp/pick.h>         // lesson 04
#include <bsp/query.h>        // lesson 05
#include <geom/mesh.h>        // lesson 02
#include <geom/plane.h>       // lesson 03
#include <hal/wgpu_app.h>
#include <render/camera.h>    // lesson 02
#include <ui/bsp_layout_2d.h> // lesson 04
#include <ui/bsp_tree.h>      // lesson 04
#include <ui/earth_nav.h>     // lesson 02
#include <ui/earth_pick.h>    // lesson 02
#include <ui/nav_cursor.h>    // lesson 02
#include <ui/viewer_ui.h>     // lesson 02
#include <ui/viewer_world.h>
#include <view/annotation_colors.h>
#include <view/view_collide.h> // lesson 05
#include <view/viewer_glue.h>
#include <world/test.h> // lesson 02

#include "bsp_compile_leaf.h"
#include "bsp_query_leaf.h"
#include <render/overlay.h>
#include "render_world.h"
#include "renderer.h"
#include <view/viewer_bsp_sync.h>
#include "view_aux.h"
#include "imgui.h"
#include "imgui_impl_wgpu.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <utility>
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

// Highlight colors from qt::view. This lesson keeps the green frustum default.
using qt::view::c_def_face_color;
using qt::view::c_def_outline_color;
using qt::view::c_def_plane_color;
using qt::view::c_def_player_aabb_color;
using qt::view::c_def_solid_cell_color;
using qt::view::c_face_color;
using qt::view::c_face_lift_m;
using qt::view::c_outline_color;
using qt::view::c_plane_color;
using qt::view::c_player_aabb_color;
using qt::view::c_solid_cell_color;
constexpr float c_def_frustum_alpha = 0.12f;
const glm::vec3 c_def_frustum_color = glm::vec3(0.20f, 0.95f, 0.28f); // green: main camera clip volume (Aux)
glm::vec3       c_frustum_color     = c_def_frustum_color;
} // namespace

int main(int argc, char** argv)
{
  Renderer    renderer;
  GLFWwindow* window = nullptr;
  ImGuiIO*    io     = nullptr;
  if (!qt::hal::viewer_start_depth(argc, argv, "Quake Tech Tutorial 06", renderer, window, io))
    return 1;

  View_aux aux_view;
  if (!qt::hal::viewer_start_aux(aux_view))
    return 1;

  qt::Bsp_options  bsp_options;
  Bsp_leaf_options leaf_options;
  leaf_options.balance_weight = bsp_options.balance_weight;
  qt::Convex_polys world      = qt::build_test_world();                   // Tutorial 02
  qt::Bsp_tree     tree       = qt::compile_bsp_node(world, bsp_options); // Tutorial 04
  qt::Bsp_layout   layout     = qt::compute_bsp_layout(tree);             // Tutorial 04
  Bsp_leaf_tree    leaf_tree  = compile_bsp_leaf(world, leaf_options);    // This tutorial
  qt::Mesh         mesh       = qt::build_mesh(world);                    // Tutorial 02
  qt::Aabb         world_box  = polygon_bounds(world);                    // the hover highlight's plane is clipped to this box
  renderer.set_mesh(mesh);

  // The leaf mesh: the leaf tree's polygons, grouped per leaf, so each leaf is one range of indices. Rebuilt only when
  // the tree or the colors change (see rebuild_leaf_mesh).
  qt::view::Viewer_prefs       prefs;
  bool                         leaf_mesh_dirty = true;
  qt::Mesh                     leaf_mesh;
  std::vector<qt::Index_range> leaf_ranges;
  bool                         lock_render_set = false; // freeze the leaf draw ranges; collision stays off while locked
  int32_t                      locked_leaf     = -1;
  std::vector<qt::Index_range> locked_visible;
  auto                         rebuild_leaf_mesh = [&]()
  {
    leaf_mesh       = qt::build_mesh(leaf_polygons(leaf_tree, prefs.color_by_leaf));
    leaf_ranges     = leaf_index_ranges(leaf_tree);
    leaf_mesh_dirty = true;
    // Index ranges belong to the old mesh; drop any locked render set.
    lock_render_set = false;
    locked_leaf     = -1;
    locked_visible.clear();
  };

  rebuild_leaf_mesh();

  qt::view::Viewer_bsp_mesh_cache    mesh_cache;
  qt::view::Viewer_bsp_overlay_cache overlay_cache;
  qt::Bsp_tree_view_state            tree_view;

  qt::Camera camera;
  aux_view.reset_camera(world_box);
  Draw_options           draw_opts;
  glm::vec4              clear_color(prefs.clear_r, prefs.clear_g, prefs.clear_b, 1.0f);
  qt::ui::Viewer_session session;
  bool                   l_was_down = false;
  // Free-mouse Google Earth style: orbit/pan around a depth-picked pivot; double-click enters FPV.
  qt::ui::Earth_nav_state earth;

  const qt::ui::Earth_pivot_pick_fn earth_pick_pivot = qt::ui::earth_pick_pivot_tree_fn(tree, earth, *io);

  const qt::view::Viewer_colors pref_colors = qt::view::viewer_colors_bsp(c_frustum_color);
  auto pref_live = qt::view::viewer_live(draw_opts, camera, clear_color, tree_view, aux_view, prefs.colors_open, prefs.ssao,
                                         prefs.ssao_radius_m, prefs.ssao_bias_m, prefs.ssao_strength, pref_colors);

#ifndef __EMSCRIPTEN__
  const std::filesystem::path viewer_prefs_path = qt::view::viewer_prefs_ini_path(argc, argv);
  const bool prefs_loaded = !viewer_prefs_path.empty() && qt::view::load_viewer_prefs(viewer_prefs_path, prefs);
#else
  const bool prefs_loaded = false;
#endif
  if (prefs_loaded)
  {
    qt::view::apply_viewer_prefs(prefs, pref_live);
    rebuild_leaf_mesh();
  }
  else
    qt::view::capture_viewer_prefs(prefs, pref_live);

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

    qt::view::apply_viewer_prefs(prefs, pref_live);

    const int width  = swapchain.width;
    const int height = swapchain.height;
    qt::hal::viewer_sync_renderer_depth(renderer, width, height);

    qt::ui::viewer_release_fpv_on_esc(window, session.mouse_captured, session.esc_was_down);

    const float aspect_input = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

    const qt::Camera_input cam_input = qt::ui::viewer_read_camera_input<qt::Camera_input>(
        window, *io, session.mouse_captured, session.last_cursor_x, session.last_cursor_y);
    // L toggles a frozen leaf draw set (and forces collision off while locked).
    const bool l_down = qt::ui::viewer_key_down(window, GLFW_KEY_L);
    if (l_down && !l_was_down && !io->WantTextInput)
    {
      lock_render_set = !lock_render_set;
      if (lock_render_set)
      {
        locked_leaf    = bsp_find_leaf(leaf_tree, camera.position);
        locked_visible = leaf_ranges;
      }
      else
      {
        locked_leaf = -1;
        locked_visible.clear();
      }
    }
    l_was_down = l_down;

    qt::ui::Viewer_menu menu;
    menu.tree_open         = &tree_view.open;
    menu.tree_options_open = &tree_view.options_open;
    menu.aux_open          = &aux_view.open();
    menu.colors_open       = &prefs.colors_open;
    menu.camera_open       = &session.camera_open;
    menu.render_open       = &session.render_open;
    menu.node_bsp_open     = &prefs.node_bsp_open;
    menu.leaf_bsp_open     = &prefs.leaf_bsp_open;
    menu.show_demo         = &session.show_demo;
    qt::ui::viewer_draw_main_menu(menu);

    qt::ui::Viewer_camera_panel camera_panel;
    camera_panel.collide          = &prefs.collide;
    camera_panel.show_aux_help    = true;
    camera_panel.collide_disabled = &lock_render_set;
    camera_panel.collide_tooltip  = "Detect walls with the leaf tree and slide along them instead of passing through.\n"
                                    "Only in FPV (Camera mode). Off while the render set is locked (L).";
    camera_panel.lock_help        = "L locks the current leaf draw ranges (collision off until unlocked)";
    qt::ui::viewer_draw_camera_panel(session.camera_open, camera, earth, window, session.mouse_captured, session.last_cursor_x,
                                     session.last_cursor_y, camera_panel);

    qt::ui::Viewer_ssao_panel ssao_panel;
    ssao_panel.enabled  = &prefs.ssao;
    ssao_panel.radius_m = &prefs.ssao_radius_m;
    ssao_panel.bias_m   = &prefs.ssao_bias_m;
    ssao_panel.strength = &prefs.ssao_strength;
    qt::ui::viewer_draw_render_panel(session.render_open, draw_opts, renderer, clear_color, &ssao_panel);

    int32_t camera_leaf = bsp_find_leaf(leaf_tree, camera.position);

    qt::ui::viewer_begin_world_window(*io);
    ImGui::Separator();
    const size_t node_polygon_count = prefs.use_bsp_order ? tree.polygons.size() : world.size();
    qt::ui::viewer_world_leaf_or_node_counts(prefs.use_leaf_view, leaf_tree.polygons.size(),
                                             leaf_mesh.triangle_indices.size() / 3, node_polygon_count,
                                             mesh.triangle_indices.size() / 3);
    ImGui::Separator();
    ImGui::End();

    if (prefs.node_bsp_open)
    {
      namespace Node_style = qt::ui::Viewer_node_bsp_style;
      qt::ui::Viewer_node_bsp_frame node_bsp;
      node_bsp.style              = Node_style::balance_both_trees | Node_style::node_view_hint | Node_style::space_node_tree;
      node_bsp.balance_weight     = &bsp_options.balance_weight;
      node_bsp.on_balance_changed = [&]()
      {
        tree                  = qt::compile_bsp_node(world, bsp_options);
        layout                = qt::compute_bsp_layout(tree);
        tree_view.pinned_node = -1; // node numbers belong to the old tree
        overlay_cache.invalidate_picks();
        mesh_cache.invalidate_mesh();
        leaf_options.balance_weight = bsp_options.balance_weight;
        leaf_tree                   = compile_bsp_leaf(world, leaf_options);
        rebuild_leaf_mesh();
      };

      qt::ui::viewer_node_bsp_stats(node_bsp, tree.stats);
      node_bsp.use_bsp_order   = &prefs.use_bsp_order;
      node_bsp.depth_test      = &draw_opts.depth_test;
      node_bsp.camera_in_solid = classify_point_solid(tree, camera.position);
      qt::ui::viewer_node_bsp_window(prefs.node_bsp_open, node_bsp);
    }

    if (prefs.leaf_bsp_open)
    {
      namespace Leaf_style = qt::ui::Viewer_leaf_bsp_style;
      qt::ui::Viewer_leaf_bsp_frame leaf_bsp;
      leaf_bsp.style            = Leaf_style::draw_one_per_leaf | Leaf_style::camera_solid_line | Leaf_style::lock_render_set;
      leaf_bsp.use_leaf_view    = &prefs.use_leaf_view;
      leaf_bsp.color_by_leaf    = &prefs.color_by_leaf;
      leaf_bsp.on_color_by_leaf = [&]()
      {
        rebuild_leaf_mesh();
      };

      qt::ui::viewer_leaf_bsp_stats(leaf_bsp, leaf_tree.stats);
      leaf_bsp.camera_leaf                = camera_leaf;
      leaf_bsp.lock_render_set            = &lock_render_set;
      leaf_bsp.locked_leaf                = locked_leaf;
      leaf_bsp.locked_range_count         = locked_visible.size();
      leaf_bsp.unlocked_range_count       = leaf_ranges.size();
      leaf_bsp.on_lock_render_set_changed = [&](bool locked)
      {
        if (locked)
        {
          locked_leaf    = bsp_find_leaf(leaf_tree, camera.position);
          locked_visible = leaf_ranges;
        }
        else
        {
          locked_leaf = -1;
          locked_visible.clear();
        }
      };

      qt::ui::viewer_leaf_bsp_window(prefs.leaf_bsp_open, leaf_bsp);
    }

    if (prefs.colors_open)
    {
      if (ImGui::Begin("Annotation colors", &prefs.colors_open))
      {
        bool changed = false;
        ImGui::SeparatorText("Geom");
        changed |= ImGui::ColorEdit3("Plane", &c_plane_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Face", &c_face_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Face edges", &c_outline_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Solid cell", &c_solid_cell_color.x, ImGuiColorEditFlags_NoAlpha);
        ImGui::SeparatorText("Camera");
        changed |= ImGui::ColorEdit3("Player AABB", &c_player_aabb_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Camera frustum", &c_frustum_color.x, ImGuiColorEditFlags_NoAlpha);

        changed |= ImGui::Checkbox("Frustum fill", &aux_view.show_frustum_fill());
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Translucent clip-volume faces in Aux view.");

        ImGui::SameLine();
        changed |= ImGui::Checkbox("Frustum wireframe", &aux_view.show_frustum_wireframe());
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Screen-space edges of the clip volume.");

        ImGui::BeginDisabled(!aux_view.show_frustum_fill());
        ImGui::SetNextItemWidth(160.0f);
        changed |= ImGui::SliderFloat("Frustum alpha", &aux_view.frustum_alpha(), 0.02f, 1.00f, "%.2f");
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Blend amount of the clip-volume fill.");
        ImGui::EndDisabled();

        ImGui::SeparatorText("Highlight glow");
        changed |= ImGui::Checkbox("Highlight glow", &qt::view::c_bloom_enabled);
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Bloom the highlighted face outline.");

        ImGui::BeginDisabled(!qt::view::c_bloom_enabled);
        ImGui::SetNextItemWidth(160.0f);
        changed |= ImGui::SliderFloat("Glow intensity", &qt::view::c_bloom_intensity, 0.0f, 3.0f, "%.2f");
        ImGui::SetNextItemWidth(160.0f);
        changed |= ImGui::SliderFloat("Glow radius", &qt::view::c_bloom_radius_px, 1.0f, 24.0f, "%.1f px");
        ImGui::EndDisabled();

        if (ImGui::Button("Reset"))
        {
          c_plane_color                     = c_def_plane_color;
          c_face_color                      = c_def_face_color;
          c_outline_color                   = c_def_outline_color;
          c_solid_cell_color                = c_def_solid_cell_color;
          c_player_aabb_color               = c_def_player_aabb_color;
          c_frustum_color                   = c_def_frustum_color;
          aux_view.show_frustum_fill()      = true;
          aux_view.show_frustum_wireframe() = true;
          aux_view.frustum_alpha()          = c_def_frustum_alpha;
          qt::view::c_bloom_enabled         = qt::view::c_def_bloom_enabled;
          qt::view::c_bloom_intensity       = qt::view::c_def_bloom_intensity;
          qt::view::c_bloom_radius_px       = qt::view::c_def_bloom_radius_px;
          changed                           = true;
        }

        if (changed)
        {
          overlay_cache.invalidate_picks();
        }
      }
      ImGui::End();
    }

    // The tree window: the camera's path, what faces the camera, and a hover / pin that picks the node to light up.
    const float                    aspect    = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    glm::mat4                      view_proj = camera.projection(aspect) * camera.view();
    std::vector<qt::Bsp_path_step> camera_path;
    const int32_t                  camera_terminator = qt::bsp_find_path(tree, camera.position, camera_path);
    std::vector<uint8_t>           in_view;
    qt::bsp_nodes_in_view(tree, view_proj, camera.position, in_view);

    qt::Bsp_tree_view_frame tree_frame;
    tree_frame.tree              = &tree;
    tree_frame.layout            = &layout;
    tree_frame.camera_path       = &camera_path;
    tree_frame.camera_terminator = camera_terminator;
    tree_frame.in_view           = &in_view;
    tree_frame.eye               = camera.position;

    // Picking: with the mouse free (not in fly mode) and not over any ImGui window, the face under the cursor names
    // the node that owns it, and the tree window marks that node. Over a window ImGui wants the mouse, so this never
    // competes with hovering a node in the tree.
    const qt::Bsp_pick pick = qt::ui::viewer_hover_pick(tree, *io, session.mouse_captured, view_proj);
    tree_frame.picked_node  = pick.node;
    const int32_t highlight = qt::draw_bsp_tree_window(tree_view, tree_frame);

    const bool over_solid_term =
        tree_view.hovered_terminator >= 0 && layout.terminators[static_cast<size_t>(tree_view.hovered_terminator)].solid;
    const bool annotate_faces = !over_solid_term || tree_view.annotate_solid_faces;
    const bool tree_faces     = highlight >= 0 && annotate_faces;
    qt::view::sync_bsp_node_overlays(renderer, overlay_cache, tree, tree, layout, world_box, camera.position, highlight, pick,
                                     tree_view, true, tree_faces, c_plane_color, c_face_color, c_outline_color,
                                     c_solid_cell_color, c_face_lift_m);

    if (prefs.use_leaf_view)
    {
      if (leaf_mesh_dirty || !mesh_cache.shown_leaf)
      {
        renderer.set_mesh(leaf_mesh);
        leaf_mesh_dirty       = false;
        mesh_cache.shown_leaf = true;
      }
    }
    else
      qt::view::sync_bsp_node_mesh(mesh_cache, renderer, mesh, prefs.use_bsp_order, tree_faces, highlight, tree,
                                   camera.position, world, &mesh_cache.shown_leaf);

    if (session.show_demo)
      ImGui::ShowDemoWindow(&session.show_demo);

    // Second pane: same mesh / overlays as the main view; Earth navigation only.
    const bool aux_nav = !session.mouse_captured;
    aux_view.draw_gui("Aux view", aux_nav, qt::ui::earth_pick_pivot_aux_fn(aux_view, tree));

    const glm::vec3 position_before = camera.position;
    qt::ui::viewer_apply_earth_and_camera(earth, camera, window, aspect_input, session.mouse_captured, session.last_cursor_x,
                                          session.last_cursor_y, earth_pick_pivot, *io, cam_input);
    if (session.mouse_captured && prefs.collide && !lock_render_set)
      camera.position =
          qt::view::slide_move_solid(leaf_tree, position_before, camera.position, qt::view::Player_body::camera_radius_m);

    // Draw uses the pose after this frame's Earth zoom or FPV move, not the tree-window pose.
    view_proj   = camera.projection(aspect) * camera.view();
    camera_leaf = bsp_find_leaf(leaf_tree, camera.position);
    qt::view::sync_bsp_node_overlays(renderer, overlay_cache, tree, tree, layout, world_box, camera.position, highlight, pick,
                                     tree_view, true, tree_faces, c_plane_color, c_face_color, c_outline_color,
                                     c_solid_cell_color, c_face_lift_m);
    if (!prefs.use_leaf_view)
      qt::view::sync_bsp_node_mesh(mesh_cache, renderer, mesh, prefs.use_bsp_order, tree_faces, highlight, tree,
                                   camera.position, world, &mesh_cache.shown_leaf);
    aux_view.follow(camera.position);

    qt::ui::earth_nav_draw_feedback(earth, camera, aspect_input, session.mouse_captured);

    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    qt::hal::viewer_draw_fpv_crosshair(session.mouse_captured);
    ImGui::Render();

    renderer.bloom_options().enabled   = qt::view::c_bloom_enabled;
    renderer.bloom_options().intensity = qt::view::c_bloom_intensity;
    renderer.bloom_options().radius_px = qt::view::c_bloom_radius_px;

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

    Draw_options leaf_opts                      = draw_opts;
    leaf_opts.depth_test                        = true;
    const std::vector<qt::Index_range>* visible = lock_render_set ? &locked_visible : &leaf_ranges;

    if (aux_view.open() && aux_view.show_frustum() && aux_view.show_frustum_fill())
      renderer.set_overlay(Overlay_slot::Frustum, frustum_overlay_mesh(view_proj, c_frustum_color), false,
                           aux_view.frustum_alpha());
    else
      renderer.set_overlay(Overlay_slot::Frustum, qt::Mesh{});

    if (aux_view.open() && aux_view.show_frustum() && aux_view.show_frustum_wireframe())
      renderer.set_overlay(Overlay_slot::Frustum_edges,
                           frustum_outline_mesh(view_proj, c_frustum_color, aux_view.camera().position), true);
    else
      renderer.set_overlay(Overlay_slot::Frustum_edges, qt::Mesh{});

    if (aux_view.open())
    {
      const qt::Aabb player_box = qt::view::player_standing_aabb(camera.position);
      qt::Mesh       faces_aux  = overlay_cache.overlay_face_scene;
      qt::view::append_mesh(faces_aux, aabb_overlay_mesh(player_box, c_player_aabb_color));
      renderer.set_overlay(Overlay_slot::Face, faces_aux, false);
    }

    Ssao_options ssao_opts;
    ssao_opts.enabled          = prefs.ssao;
    ssao_opts.radius_m         = prefs.ssao_radius_m;
    ssao_opts.bias_m           = prefs.ssao_bias_m;
    ssao_opts.strength         = prefs.ssao_strength;
    const qt::Aabb ssao_player = qt::view::player_standing_aabb(camera.position);
    ssao_opts.player_aabb      = true;
    ssao_opts.aabb_lo          = ssao_player.lo;
    ssao_opts.aabb_hi          = ssao_player.hi;

    if (aux_view.open() && aux_view.has_target())
    {
      const glm::mat4       aux_vp   = aux_view.view_proj();
      WGPURenderPassEncoder aux_pass = aux_view.begin_pass(encoder, cc);
      if (aux_pass)
        renderer.draw_sky(aux_pass, aux_vp, 1);

      if (aux_pass)
      {
        // Aux back-face cull is this pane's checkbox (default on): outside orbit of
        // inward-facing walls is a dollhouse. Always depth-test: BSP order is for the player.
        Draw_options aux_opts   = prefs.use_leaf_view ? leaf_opts : draw_opts;
        aux_opts.ambient        = std::max(aux_opts.ambient, 0.45f);
        aux_opts.back_face_cull = aux_view.back_face_cull();
        aux_opts.depth_test     = true;
        if (prefs.use_leaf_view)
          renderer.draw(aux_pass, aux_vp, camera.position, aux_opts, visible, Uniform_bank::Aux);
        else
          renderer.draw(aux_pass, aux_vp, camera.position, aux_opts, nullptr, Uniform_bank::Aux);
        renderer.draw_overlays(aux_pass, aux_vp, camera.position, aux_opts, Uniform_bank::Aux, aux_view.width(),
                               aux_view.height());
        aux_view.end_pass(aux_pass);
        renderer.resolve_aux_scene(encoder, aux_view.display_view(), aux_view.color_view(), aux_view.depth_view(), aux_vp,
                                   aux_view.camera().position, ssao_opts, aux_view.width(), aux_view.height());
        renderer.apply_bloom(encoder, aux_view.display_view(), aux_view.depth_view(), aux_vp, camera.position, aux_opts,
                             Uniform_bank::Aux, aux_view.width(), aux_view.height());
      }
    }

    if (aux_view.open())
      renderer.set_overlay(Overlay_slot::Face, overlay_cache.overlay_face_scene, false);

    // Painter's order does not write depth. Leaf view already forces the depth test on.
    if (prefs.ssao && !prefs.use_leaf_view && !draw_opts.depth_test)
    {
      renderer.write_ssao_depth(encoder, view_proj, camera.position, draw_opts);
      scene_depth.depthLoadOp = WGPULoadOp_Load;
    }

    WGPURenderPassEncoder scene_pass = wgpuCommandEncoderBeginRenderPass(encoder, &scene_desc);

    renderer.draw_sky(scene_pass, view_proj);

    if (prefs.use_leaf_view)
    {
      // Leaves are convex and their faces point into empty space, so the depth buffer alone is correct.
      renderer.draw(scene_pass, view_proj, camera.position, leaf_opts, visible);
    }
    else
      renderer.draw(scene_pass, view_proj, camera.position, draw_opts);
    // The highlight plane, the picked face and its outline, after the scene. Same uniform inputs as the draw above
    // (see Renderer::draw_overlays).
    renderer.draw_overlays(scene_pass, view_proj, camera.position, draw_opts);
    wgpuRenderPassEncoderEnd(scene_pass);
    wgpuRenderPassEncoderRelease(scene_pass);
    if (renderer.scene_color_view() && renderer.depth_view())
    {
      renderer.resolve_scene(encoder, swapchain.texture_view, view_proj, camera.position, ssao_opts);
    }
    renderer.apply_bloom(encoder, swapchain.texture_view, renderer.depth_view(), view_proj, camera.position, draw_opts,
                         Uniform_bank::Scene, static_cast<uint32_t>(width), static_cast<uint32_t>(height));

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
    qt::view::capture_viewer_prefs(prefs, pref_live);
  }
#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_END;
#endif

#ifndef __EMSCRIPTEN__
  if (!viewer_prefs_path.empty())
  {
    qt::view::capture_viewer_prefs(prefs, pref_live);
    qt::view::save_viewer_prefs(viewer_prefs_path, prefs);
  }
#endif

  aux_view.shutdown();
  renderer.shutdown();
  qt::hal::viewer_shutdown();
  return 0;
}
