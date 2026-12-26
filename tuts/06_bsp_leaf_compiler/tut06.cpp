// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 06: the solid leaf compiler (bsp_compile_leaf). The viewer draws the leaf tree by default: one draw per
// leaf with the depth test on, no sorting. Collision and line of sight use the leaf tree. The node tree (lesson 04)
// is still compiled and shown as the oracle, with its painter's order and BSP tree window.
// The real application is defined later.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <bsp/compile_node.h>  // lesson 04
#include <bsp/pick.h>          // lesson 04
#include <bsp/query.h>         // lesson 04
#include <geom/mesh.h>         // lesson 02
#include <geom/plane.h>        // lesson 03
#include <hal/wgpu_app.h>
#include <render/camera.h>     // lesson 02
#include <ui/bsp_layout_2d.h>  // lesson 04
#include <ui/bsp_tree.h>       // lesson 04
#include <ui/earth_nav.h>      // lesson 02
#include <ui/earth_pick.h>     // lesson 02
#include <ui/nav_cursor.h>     // lesson 02
#include <ui/viewer_ui.h>      // lesson 02
#include <view/annotation_colors.h>
#include <view/viewer_glue.h>
#include <world/test.h>        // lesson 02

#include "bsp_compile_leaf.h"
#include "bsp_query_leaf.h"
#include "render_overlay.h"
#include "render_world.h"
#include "renderer.h"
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

  const std::vector<qt::Convex_polygon> world = qt::build_test_world(); // Tutorial 02
  qt::Bsp_options                       bsp_options;
  qt::Bsp_tree                          tree = qt::compile_bsp_node(world, bsp_options); // Tutorial 04
  Bsp_leaf_options                  leaf_options;
  leaf_options.balance_weight           = bsp_options.balance_weight;
  Bsp_leaf_tree               leaf_tree = compile_bsp_leaf(world, leaf_options); // This tutorial
  qt::Mesh                        mesh      = qt::build_mesh(world); // Tutorial 02
  qt::Aabb                    world_box = polygon_bounds(world); // the hover highlight's plane is clipped to this box

  // The leaf mesh: the leaf tree's polygons, grouped per leaf, so each leaf is one range of indices. Rebuilt only when
  // the tree or the colors change (see rebuild_leaf_mesh).
  bool                     color_by_leaf   = true;
  bool                     leaf_mesh_dirty = true;
  qt::Mesh                     leaf_mesh;
  std::vector<qt::Index_range> leaf_ranges;
  bool                     lock_render_set = false; // freeze the leaf draw ranges; collision stays off while locked
  int32_t                  locked_leaf     = -1;
  std::vector<qt::Index_range> locked_visible;
  auto                     rebuild_leaf_mesh = [&]()
  {
    leaf_mesh       = qt::build_mesh(leaf_polygons(leaf_tree, color_by_leaf));
    leaf_ranges     = leaf_index_ranges(leaf_tree);
    leaf_mesh_dirty = true;
    // Index ranges belong to the old mesh; drop any locked render set.
    lock_render_set = false;
    locked_leaf     = -1;
    locked_visible.clear();
  };

  rebuild_leaf_mesh();

  bool                  use_leaf_view = true;  // draw the leaf tree: one draw per leaf, depth test on
  bool                  shown_leaf    = false; // which mesh the GPU holds right now
  bool                  use_bsp_order = true;
  bool                  mesh_dirty    = true;
  bool                  collide       = true;
  std::vector<uint32_t> shown_order;
  std::vector<uint8_t>  highlight_state;
  int32_t               shown_highlight       = -1;
  int32_t               shown_plane           = -1; // node whose plane the overlay holds (-1: none)
  int32_t               shown_face            = -1; // polygon / tree-face key whose fill the overlays hold (-1: none)
  int32_t               shown_face_steps      = 0;  // that outline's width, in 2 mm steps
  int32_t               shown_solid_cell_term = -1; // solid S terminator whose cell is in the Face overlay (-1: none)
  glm::vec3             shown_player_aabb     = glm::vec3(1.0e9f); // last camera.position baked into Face overlay
  qt::Mesh                  overlay_face_scene;                       // Face slot without the player AABB (AABB is Aux only)
  qt::Bsp_layout            layout                = qt::compute_bsp_layout(tree); // Tutorial 04
  qt::Bsp_tree_view_state   tree_view;
  glm::vec3             los_target(9.0f, 3.0f, 1.5f); // the middle of room B, seen through the doorway from the start

  qt::Camera camera;
  aux_view.reset_camera(world_box);
  Draw_options draw_opts;
  bool         ssao          = true;
  float        ssao_radius_m = 0.55f;
  float        ssao_bias_m   = 0.03f;
  float        ssao_strength = 0.85f;
  glm::vec4    clear_color(0.12f, 0.14f, 0.18f, 1.0f);
  bool         camera_open    = true;
  bool         render_open    = true;
  bool         show_demo      = false;
  bool         colors_open    = false;
  bool         mouse_captured = false;
  bool         esc_was_down   = false;
  bool         l_was_down     = false;
  double       last_cursor_x  = 0.0;
  double       last_cursor_y  = 0.0;
  // Free-mouse Google Earth style: orbit/pan around a depth-picked pivot; double-click enters FPV.
  qt::ui::Earth_nav_state earth;


  const qt::ui::Earth_pivot_pick_fn earth_pick_pivot = qt::ui::earth_pick_pivot_tree_fn(tree, earth, *io);

#ifndef __EMSCRIPTEN__
  const std::filesystem::path exe_dir = qt::hal::viewer_exe_directory(argc, argv);
  const std::filesystem::path viewer_prefs_path = exe_dir.empty() ? std::filesystem::path{} : (exe_dir / "viewer.ini");
  {
    qt::view::Viewer_prefs prefs;
    if (!viewer_prefs_path.empty() && qt::view::load_viewer_prefs(viewer_prefs_path, prefs))
    {
      collide                        = prefs.collide;
      use_leaf_view                  = prefs.use_leaf_view;
      color_by_leaf                  = prefs.color_by_leaf;
      use_bsp_order                  = prefs.use_bsp_order;
      draw_opts.back_face_cull       = prefs.back_face_cull;
      draw_opts.edges                = prefs.edges;
      draw_opts.lighting             = prefs.lighting;
      draw_opts.depth_test           = prefs.depth_test;
      draw_opts.grid                 = prefs.grid;
      draw_opts.light_radius_m       = prefs.light_radius_m;
      draw_opts.light_intensity      = prefs.light_intensity;
      draw_opts.ambient              = prefs.ambient;
      draw_opts.grid_spacing_m       = prefs.grid_spacing_m;
      camera.move_speed_mps          = prefs.move_speed_mps;
      clear_color.x                  = prefs.clear_r;
      clear_color.y                  = prefs.clear_g;
      clear_color.z                  = prefs.clear_b;
      tree_view.open                 = prefs.tree_open;
      aux_view.open()                = prefs.aux_open;
      aux_view.show_frustum()        = prefs.aux_show_frustum;
      aux_view.show_frustum_wireframe() = prefs.aux_show_frustum_wireframe;
      aux_view.show_frustum_fill()      = prefs.aux_show_frustum_fill;
      aux_view.frustum_alpha()          = prefs.aux_frustum_alpha;
      aux_view.follow_player()    = prefs.aux_follow_player;
      aux_view.back_face_cull()   = prefs.aux_back_face_cull;
      tree_view.annotate_solid_faces = prefs.annotate_solid_faces;
      tree_view.annotate_solid_cell  = prefs.annotate_solid_cell;
      colors_open                    = prefs.colors_open;
      c_plane_color                  = prefs.color_plane;
      c_face_color                   = prefs.color_face;
      c_outline_color                = prefs.color_outline;
      c_solid_cell_color             = prefs.color_solid_cell;
      c_player_aabb_color            = prefs.color_player_aabb;
      c_frustum_color                = prefs.color_frustum;
      qt::view::c_bloom_enabled   = prefs.bloom_enabled;
      qt::view::c_bloom_intensity = prefs.bloom_intensity;
      qt::view::c_bloom_radius_px = prefs.bloom_radius_px;
      ssao                           = prefs.ssao;
      ssao_radius_m                  = prefs.ssao_radius_m;
      ssao_bias_m                    = prefs.ssao_bias_m;
      ssao_strength                  = prefs.ssao_strength;
      rebuild_leaf_mesh();
    }
  }
#endif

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
    menu.colors_open       = &colors_open;
    menu.camera_open       = &camera_open;
    menu.render_open       = &render_open;
    menu.show_demo         = &show_demo;
    qt::ui::viewer_draw_main_menu(menu);

    qt::ui::Viewer_camera_panel camera_panel;
    camera_panel.collide         = &collide;
    camera_panel.show_aux_help   = true;
    camera_panel.collide_disabled = &lock_render_set;
    camera_panel.collide_tooltip =
        "Detect walls with the leaf tree and slide along them instead of passing through.\n"
        "Only in FPV (Camera mode). Off while the render set is locked (L).";
    camera_panel.lock_help = "L locks the current leaf draw ranges (collision off until unlocked)";
    qt::ui::viewer_draw_camera_panel(camera_open, camera, earth, window, mouse_captured, last_cursor_x,
                                   last_cursor_y, camera_panel);

    qt::ui::Viewer_ssao_panel ssao_panel;
    ssao_panel.enabled  = &ssao;
    ssao_panel.radius_m = &ssao_radius_m;
    ssao_panel.bias_m   = &ssao_bias_m;
    ssao_panel.strength = &ssao_strength;
    qt::ui::viewer_draw_render_panel(render_open, draw_opts, renderer, clear_color, &ssao_panel);

    qt::ui::viewer_begin_world_window(*io);
    ImGui::Separator();
    if (use_leaf_view)
      ImGui::Text("Leaf polygons: %zu  Triangles: %zu", leaf_tree.polygons.size(), leaf_mesh.triangle_indices.size() / 3);
    else
    {
      const size_t polygon_count = use_bsp_order ? tree.polygons.size() : world.size();
      ImGui::Text("Polygons: %zu  Triangles: %zu", polygon_count, mesh.triangle_indices.size() / 3);
    }
    ImGui::Separator();

    // Which tree is drawn. The leaf tree is the default; the node tree stays as the oracle and the painter's order.
    ImGui::Checkbox("Draw the leaf tree (one draw per leaf)", &use_leaf_view);
    if (ImGui::Checkbox("Color by leaf", &color_by_leaf))
      rebuild_leaf_mesh();

    if (use_leaf_view)
      ImGui::TextDisabled("Leaves are convex, so the depth test alone orders them. No sorting is needed.");

    // Solid node BSP tree (lesson 04): compile stats, painter's order, and the oracle line of sight.
    ImGui::Separator();
    ImGui::Text("Solid node BSP tree");
    if (ImGui::SliderFloat("Balance weight (both trees)", &bsp_options.balance_weight, 0.0f, 4.0f))
    {
      tree                        = qt::compile_bsp_node(world, bsp_options);
      layout                      = qt::compute_bsp_layout(tree);
      tree_view.pinned_node       = -1; // node numbers belong to the old tree
      shown_plane                 = -1; // so the overlays are rebuilt from the new tree
      shown_face                  = -2;
      mesh_dirty                  = true;
      leaf_options.balance_weight = bsp_options.balance_weight;
      leaf_tree                   = compile_bsp_leaf(world, leaf_options);
      rebuild_leaf_mesh();
    }
    ImGui::Text("Nodes %zu  depth %u  splits %zu", tree.stats.node_count, tree.stats.max_depth, tree.stats.split_count);
    ImGui::Text("Polygons %zu -> %zu after splitting", tree.stats.polygons_in, tree.stats.polygons_out);
    ImGui::Text("Terminators: %zu empty, %zu solid", tree.stats.empty_terminators, tree.stats.solid_terminators);
    ImGui::Checkbox("Draw in BSP back-to-front order", &use_bsp_order);
    ImGui::Checkbox("Depth test", &draw_opts.depth_test);
    ImGui::TextDisabled("Turn the depth test off to see painter's order alone (node view only)");
    ImGui::Text("Camera is in %s space (node tree)", classify_point_solid(tree, camera.position) ? "SOLID" : "empty");
    ImGui::DragFloat3("Line-of-sight target (m)", &los_target.x, 0.05f);
    ImGui::Text("Line of sight to target: node tree %s",
                line_of_sight_clear(tree, camera.position, los_target) ? "clear" : "BLOCKED");

    // Solid leaf tree (lesson 06): the leaves hold the polygons, so collision and line of sight use this tree.
    ImGui::Separator();
    ImGui::Text("Solid leaf tree");
    ImGui::Text("Leaves %zu  nodes %zu  depth %u", leaf_tree.stats.leaf_count, leaf_tree.stats.node_count,
                leaf_tree.stats.max_depth);
    ImGui::Text("Polygons %zu -> %zu after splitting", leaf_tree.stats.polygons_in, leaf_tree.stats.polygons_out);
    const int32_t camera_leaf = bsp_find_leaf(leaf_tree, camera.position);
    if (camera_leaf >= 0)
      ImGui::Text("Camera is in leaf %d (empty space)", camera_leaf);
    else
      ImGui::Text("Camera is in SOLID space");
    if (lock_render_set)
    {
      ImGui::Text("Leaf draw locked: %zu ranges (from leaf %d)", locked_visible.size(), locked_leaf);
      ImGui::TextDisabled("Lock freezes the current per-leaf index ranges; fly freely");
    }
    else
      ImGui::Text("Leaf draw: all %zu per-leaf ranges", leaf_ranges.size());
    ImGui::Text("Line of sight to target: leaf tree %s",
                line_of_sight_clear(leaf_tree, camera.position, los_target) ? "clear" : "BLOCKED");
    {
      const bool was_locked = lock_render_set;
      if (ImGui::Checkbox("Lock render set (L)", &lock_render_set))
      {
        if (lock_render_set && !was_locked)
        {
          locked_leaf    = bsp_find_leaf(leaf_tree, camera.position);
          locked_visible = leaf_ranges;
        }
        else if (!lock_render_set && was_locked)
        {
          locked_leaf = -1;
          locked_visible.clear();
        }
      }

      if (lock_render_set)
      {
        if (locked_leaf >= 0)
          ImGui::TextDisabled("Frozen draw from leaf %d (%zu ranges); fly freely", locked_leaf, locked_visible.size());
        else
          ImGui::TextDisabled("Locked with full set (camera was in solid)");
      }
    }

    ImGui::Separator();
    ImGui::End();

    if (colors_open)
    {
      if (ImGui::Begin("Annotation colors", &colors_open))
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
          c_plane_color       = c_def_plane_color;
          c_face_color        = c_def_face_color;
          c_outline_color     = c_def_outline_color;
          c_solid_cell_color  = c_def_solid_cell_color;
          c_player_aabb_color = c_def_player_aabb_color;
          c_frustum_color     = c_def_frustum_color;
          aux_view.show_frustum_fill()      = true;
          aux_view.show_frustum_wireframe() = true;
          aux_view.frustum_alpha()          = c_def_frustum_alpha;
          qt::view::c_bloom_enabled   = qt::view::c_def_bloom_enabled;
          qt::view::c_bloom_intensity = qt::view::c_def_bloom_intensity;
          qt::view::c_bloom_radius_px = qt::view::c_def_bloom_radius_px;
          changed             = true;
        }

        if (changed)
        {
          shown_plane       = -1;
          shown_face        = -2;
          shown_player_aabb = glm::vec3(1.0e9f);
        }
      }
      ImGui::End();
    }

    // The tree window: the camera's path, what faces the camera, and a hover / pin that picks the node to light up.
    const float                aspect    = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const glm::mat4            view_proj = camera.projection(aspect) * camera.view();
    std::vector<qt::Bsp_path_step> camera_path;
    const int32_t              camera_terminator = qt::bsp_find_path(tree, camera.position, camera_path);
    std::vector<uint8_t>       in_view;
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
    const qt::Bsp_pick pick = qt::ui::viewer_hover_pick(tree, *io, mouse_captured, view_proj);
    tree_frame.picked_node = pick.node;
    const int32_t highlight = qt::draw_bsp_tree_window(tree_view, tree_frame);

    const bool over_solid_term =
        tree_view.hovered_terminator >= 0 && layout.terminators[static_cast<size_t>(tree_view.hovered_terminator)].solid;
    const bool annotate_faces = !over_solid_term || tree_view.annotate_solid_faces;
    const bool annotate_cell  = over_solid_term && tree_view.annotate_solid_cell;
    const bool tree_faces     = highlight >= 0 && annotate_faces;
    const bool want_plane     = tree_faces;

    const int32_t plane_node = want_plane ? highlight : -1;
    if (plane_node != shown_plane)
    {
      shown_plane = plane_node;
      if (plane_node >= 0)
        // BSP-tree hover: no depth test so the plane shows through walls.
        renderer.set_overlay(
            Overlay_slot::Plane,
            plane_overlay_mesh(tree.planes[static_cast<size_t>(tree.nodes[static_cast<size_t>(plane_node)].plane)], world_box,
                               c_plane_color, c_face_lift_m),
            false);
      else
        renderer.set_overlay(Overlay_slot::Plane, qt::Mesh{});
    }

    const int32_t cell_term  = annotate_cell ? tree_view.hovered_terminator : -1;
    const int32_t face_id    = tree_faces ? (-2 - highlight) : (annotate_cell ? (-1000 - cell_term) : pick.polygon);
    const int32_t face_steps = (tree_faces || annotate_cell)
                                   ? 5
                                   : (pick.polygon >= 0 ? static_cast<int32_t>(outline_width_m(pick.distance_m) * 500.0f) : 0);
    if (face_id != shown_face || face_steps != shown_face_steps || cell_term != shown_solid_cell_term ||
        camera.position != shown_player_aabb)
    {
      shown_face            = face_id;
      shown_face_steps      = face_steps;
      shown_solid_cell_term = cell_term;
      shown_player_aabb     = camera.position;
      qt::Mesh faces;
      qt::Mesh outlines;
      if (tree_faces)
      {
        const qt::Bsp_node& node  = tree.nodes[static_cast<size_t>(highlight)];
        const float     width = static_cast<float>(face_steps) / 500.0f;
        std::vector<qt::Convex_polygon> node_faces;
        node_faces.reserve(node.polygon_count);
        for (uint32_t k = 0; k < node.polygon_count; ++k)
        {
          const qt::Convex_polygon& face = tree.polygons[static_cast<size_t>(node.first_polygon) + k];
          node_faces.push_back(face);
          qt::view::append_mesh(faces, face_overlay_mesh(face, c_face_lift_m, c_face_color));
        }
        if (node.polygon_count <= 1)
        {
          if (node.polygon_count == 1)
            qt::view::append_mesh(outlines, face_outline_mesh(node_faces[0], width, c_face_lift_m, c_outline_color));
        }
        else
          qt::view::append_mesh(outlines, region_outline_mesh(node_faces, width, c_face_lift_m, c_outline_color));
      }

      if (annotate_cell)
      {
        const qt::Bsp_layout_terminator& term = layout.terminators[static_cast<size_t>(cell_term)];
        std::vector<qt::Bsp_path_step>   path;
        if (qt::bsp_path_to_terminator(tree, term.parent, term.is_back, path))
          qt::view::append_mesh(faces, solid_cell_overlay_mesh(tree, path, world_box, c_solid_cell_color, c_face_lift_m));
      }
      else if (pick.polygon >= 0 && !tree_faces)
      {
        const qt::Convex_polygon& face = tree.polygons[static_cast<size_t>(pick.polygon)];
        qt::view::append_mesh(faces, face_overlay_mesh(face, c_face_lift_m, c_face_color));
        qt::view::append_mesh(outlines,
                     face_outline_mesh(face, static_cast<float>(face_steps) / 500.0f, c_face_lift_m, c_outline_color));
      }
      // AABB fill is Aux only: overlay cull is off, so from inside the box the front face covers the main view.
      overlay_face_scene = faces;
      renderer.set_overlay(Overlay_slot::Face, overlay_face_scene, false);
      renderer.set_overlay(Overlay_slot::Outline, outlines, false);
    }

    // The GPU holds one mesh at a time. The leaf mesh is static: it changes only with the tree or the colors.
    // The node mesh depends on the eye (painter's order) and the highlight, so it is re-uploaded only when they change.
    if (use_leaf_view)
    {
      if (leaf_mesh_dirty || !shown_leaf)
      {
        renderer.set_mesh(leaf_mesh);
        leaf_mesh_dirty = false;
        shown_leaf      = true;
      }
    }
    else
    {
      // The highlight needs the tree's own (split) polygons, so it only applies in BSP order.
      std::vector<uint32_t> want_order;
      if (use_bsp_order)
        qt::bsp_back_to_front(tree, camera.position, want_order);
      const int32_t want_highlight = (use_bsp_order && tree_faces) ? highlight : -1;
      if (mesh_dirty || shown_leaf || want_order != shown_order || want_highlight != shown_highlight)
      {
        if (want_highlight >= 0)
          qt::view::fill_bsp_node_highlight(tree, want_highlight, highlight_state);
        else
          highlight_state.clear();

        if (want_order.empty())
          mesh = qt::build_mesh(world);
        else
          mesh = qt::build_mesh(tree.polygons, want_order, highlight_state);
        renderer.set_mesh(mesh);
        shown_order     = std::move(want_order);
        shown_highlight = want_highlight;
        mesh_dirty      = false;
        shown_leaf      = false;
      }
    }

    if (show_demo)
      ImGui::ShowDemoWindow(&show_demo);

    // Second pane: same mesh / overlays as the main view; Earth navigation only.
    aux_view.follow(camera.position);
    const bool aux_nav = !mouse_captured;
    aux_view.draw_gui("Aux view", aux_nav, qt::ui::earth_pick_pivot_aux_fn(aux_view, tree));

    const glm::vec3 position_before = camera.position;
    qt::ui::viewer_apply_earth_and_camera(earth, camera, window, aspect_input, mouse_captured, last_cursor_x,
                                          last_cursor_y, earth_pick_pivot, *io, cam_input);
    if (mouse_captured && collide && !lock_render_set)
      camera.position = qt::view::slide_move_solid(leaf_tree, position_before, camera.position, qt::view::Player_body::camera_radius_m);


    qt::ui::earth_nav_draw_feedback(earth, camera, aspect_input, mouse_captured);

    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    qt::hal::viewer_draw_fpv_crosshair(mouse_captured);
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

    Draw_options leaf_opts                  = draw_opts;
    leaf_opts.depth_test                    = true;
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
      qt::Mesh faces_aux = overlay_face_scene;
      qt::view::append_mesh(faces_aux, aabb_overlay_mesh(player_box, c_player_aabb_color));
      renderer.set_overlay(Overlay_slot::Face, faces_aux, false);
    }

    Ssao_options ssao_opts;
    ssao_opts.enabled         = ssao;
    ssao_opts.radius_m        = ssao_radius_m;
    ssao_opts.bias_m          = ssao_bias_m;
    ssao_opts.strength        = ssao_strength;
    const qt::Aabb ssao_player = qt::view::player_standing_aabb(camera.position);
    ssao_opts.player_aabb     = true;
    ssao_opts.aabb_lo         = ssao_player.lo;
    ssao_opts.aabb_hi         = ssao_player.hi;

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
        Draw_options aux_opts   = use_leaf_view ? leaf_opts : draw_opts;
        aux_opts.ambient        = std::max(aux_opts.ambient, 0.45f);
        aux_opts.back_face_cull = aux_view.back_face_cull();
        aux_opts.depth_test     = true;
        if (use_leaf_view)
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
      renderer.set_overlay(Overlay_slot::Face, overlay_face_scene, false);

    // Painter's order does not write depth. Leaf view already forces the depth test on.
    if (ssao && !use_leaf_view && !draw_opts.depth_test)
    {
      renderer.write_ssao_depth(encoder, view_proj, camera.position, draw_opts);
      scene_depth.depthLoadOp = WGPULoadOp_Load;
    }

    WGPURenderPassEncoder scene_pass = wgpuCommandEncoderBeginRenderPass(encoder, &scene_desc);

    renderer.draw_sky(scene_pass, view_proj);

    if (use_leaf_view)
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
  }
#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_END;
#endif

#ifndef __EMSCRIPTEN__
  if (!viewer_prefs_path.empty())
  {
    qt::view::Viewer_prefs prefs;
    prefs.collide              = collide;
    prefs.use_leaf_view        = use_leaf_view;
    prefs.color_by_leaf        = color_by_leaf;
    prefs.use_bsp_order        = use_bsp_order;
    prefs.back_face_cull       = draw_opts.back_face_cull;
    prefs.edges                = draw_opts.edges;
    prefs.lighting             = draw_opts.lighting;
    prefs.depth_test           = draw_opts.depth_test;
    prefs.grid                 = draw_opts.grid;
    prefs.tree_open            = tree_view.open;
    prefs.aux_open             = aux_view.open();
    prefs.aux_show_frustum     = aux_view.show_frustum();
    prefs.aux_show_frustum_wireframe = aux_view.show_frustum_wireframe();
    prefs.aux_show_frustum_fill      = aux_view.show_frustum_fill();
    prefs.aux_frustum_alpha         = aux_view.frustum_alpha();
    prefs.aux_follow_player  = aux_view.follow_player();
    prefs.aux_back_face_cull = aux_view.back_face_cull();
    prefs.annotate_solid_faces = tree_view.annotate_solid_faces;
    prefs.annotate_solid_cell  = tree_view.annotate_solid_cell;
    prefs.light_radius_m       = draw_opts.light_radius_m;
    prefs.light_intensity      = draw_opts.light_intensity;
    prefs.ambient              = draw_opts.ambient;
    prefs.grid_spacing_m       = draw_opts.grid_spacing_m;
    prefs.move_speed_mps       = camera.move_speed_mps;
    prefs.clear_r              = clear_color.x;
    prefs.clear_g              = clear_color.y;
    prefs.clear_b              = clear_color.z;
    prefs.colors_open          = colors_open;
    prefs.color_plane          = c_plane_color;
    prefs.color_face           = c_face_color;
    prefs.color_outline        = c_outline_color;
    prefs.color_solid_cell     = c_solid_cell_color;
    prefs.color_player_aabb    = c_player_aabb_color;
    prefs.color_frustum        = c_frustum_color;
    prefs.bloom_enabled   = qt::view::c_bloom_enabled;
    prefs.bloom_intensity = qt::view::c_bloom_intensity;
    prefs.bloom_radius_px = qt::view::c_bloom_radius_px;
    prefs.ssao                    = ssao;
    prefs.ssao_radius_m           = ssao_radius_m;
    prefs.ssao_bias_m             = ssao_bias_m;
    prefs.ssao_strength           = ssao_strength;
    qt::view::save_viewer_prefs(viewer_prefs_path, prefs);
  }
#endif

  aux_view.shutdown();
  renderer.shutdown();
  qt::hal::viewer_shutdown();
  return 0;
}
