// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Application: seeded brush CSG generates a rooms world; the viewer compiles, portals, PVS-culls,
// saves/loads, and walks that world. Tutorial snapshots stay under tuts/.
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include "bsp_compile_leaf.h"
#include <bsp/compile_node.h>
#include <ui/bsp_layout_2d.h>
#include <bsp/pick.h>
#include <bsp/query.h>
#include <bsp/query_leaf.h>
#include <render/camera.h>
#include <ui/nav_cursor.h>
#include <ui/earth_nav.h>  // lesson 02
#include <ui/earth_pick.h>
#include <ui/viewer_ui.h>
#include "csg_world.h"
#include <cull/frustum.h>
#include <geom/plane.h>
#include <geom/mesh.h>
#include <portal/ops.h>
#include "pvs_calc.h"
#include <pvs/set.h>
#include "render_overlay.h"
#include "render_world.h"
#include "renderer.h"
#include <hal/wgpu_app.h>
#include <view/annotation_colors.h>
#include <view/leaf_skeleton.h>
#include <view/viewer_glue.h>

#include <ui/bsp_tree.h>
#include <view/view_aux.h>
#include <world/io.h>
#include "world_validate.h"

#include "imgui.h"
#include "imgui_impl_wgpu.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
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
// What the BSP tree hover / pin highlight drives in the 3D view (lesson 07).
enum class Bsp_tree_highlight_kind : uint8_t
{
  Node_geom, // yellow plane + polygon tint (node tree)
  Portal,    // accent the portal for that leaf-tree node (tree diagram shows the leaf skeleton)
};

constexpr const char* c_bsp_tree_help_node =
    "Hover a node to light its polygons in 3D (turn on BSP order). Click to pin; click again to unpin.";
constexpr const char* c_bsp_tree_help_portal =
    "Hover a leaf-tree node to accent its portal. Click to pin; click again to unpin.";

struct Bsp_tree_highlight_ui
{
  Bsp_tree_highlight_kind* kind{nullptr};
  int32_t*                 pinned_node{nullptr};
  const char**             hover_help{nullptr};
};

void draw_bsp_tree_highlight_radios_(void* user)
{
  Bsp_tree_highlight_ui&        ui       = *static_cast<Bsp_tree_highlight_ui*>(user);
  const Bsp_tree_highlight_kind previous = *ui.kind;
  int                           kind     = static_cast<int>(*ui.kind);
  ImGui::TextUnformatted("Highlight:");
  ImGui::SameLine();
  if (ImGui::RadioButton("Node geom", &kind, static_cast<int>(Bsp_tree_highlight_kind::Node_geom)))
    *ui.kind = Bsp_tree_highlight_kind::Node_geom;

  ImGui::SameLine();
  if (ImGui::RadioButton("Portal", &kind, static_cast<int>(Bsp_tree_highlight_kind::Portal)))
    *ui.kind = Bsp_tree_highlight_kind::Portal;

  if (*ui.kind != previous)
    *ui.pinned_node = -1; // node numbers belong to the other tree

  if (ui.hover_help != nullptr)
    *ui.hover_help = (*ui.kind == Bsp_tree_highlight_kind::Portal) ? c_bsp_tree_help_portal : c_bsp_tree_help_node;
}

// Face hover names a node-tree plane. Initial portals sit on leaf-tree node planes, so match by facing and distance.
bool planes_face_same_(const qt::Plane& a, const qt::Plane& b)
{
  if (glm::dot(a.normal, b.normal) > 0.999f)
    return std::fabs(a.distance - b.distance) <= qt::c_plane_epsilon;

  return false;
}



// Highlight colors from qt::view.
using qt::view::c_active_edge_color;
using qt::view::c_active_miss_color;
using qt::view::c_active_miss_edge;
using qt::view::c_active_portal_color;
using qt::view::c_camera_line_color;
using qt::view::c_def_active_edge_color;
using qt::view::c_def_active_miss_color;
using qt::view::c_def_active_miss_edge;
using qt::view::c_def_active_portal_color;
using qt::view::c_def_camera_line_color;
using qt::view::c_def_face_color;
using qt::view::c_def_frustum_alpha;
using qt::view::c_def_frustum_color;
using qt::view::c_def_outline_color;
using qt::view::c_def_plane_color;
using qt::view::c_def_player_aabb_color;
using qt::view::c_def_portal_color;
using qt::view::c_def_portal_hover_color;
using qt::view::c_def_portal_initial_color;
using qt::view::c_def_portal_look_color;
using qt::view::c_def_portal_outline_color;
using qt::view::c_def_portal_outline_thickness;
using qt::view::c_def_portal_outline_unit;
using qt::view::c_def_portal_tree_color;
using qt::view::c_def_solid_cell_color;
using qt::view::c_face_color;
using qt::view::c_face_lift_m;
using qt::view::c_frustum_color;
using qt::view::c_outline_color;
using qt::view::c_plane_color;
using qt::view::c_player_aabb_color;
using qt::view::c_portal_color;
using qt::view::c_portal_hover_color;
using qt::view::c_portal_initial_color;
using qt::view::c_portal_look_color;
using qt::view::c_portal_outline_color;
using qt::view::c_portal_outline_thickness;
using qt::view::c_portal_outline_unit;
using qt::view::c_portal_tree_color;
using qt::view::c_solid_cell_color;
using qt::view::portal_outline_stroke_px;
#ifndef __EMSCRIPTEN__
#endif


#ifndef __EMSCRIPTEN__
#endif
} // namespace

int main(int argc, char** argv)
{
  Renderer    renderer;
  GLFWwindow* window = nullptr;
  ImGuiIO*    io     = nullptr;
  if (!qt::hal::viewer_start_depth(argc, argv, "quake-tech", renderer, window, io))
    return 1;

  qt::View_aux aux_view;
  if (!qt::hal::viewer_start_aux(aux_view))
    return 1;

  // Brush CSG rooms world: the leaf tree (portals, PVS, draw) is always compiled from the polygons. The solid node
  // tree (lesson 04 oracle, painter's order, node pick) is built on demand; see ensure_node_tree.
  int                         gen_rooms = 25;
  int                         gen_seed  = 1;
  Csg_gen_params              gen_params; // room size, hall length and so on; rooms and seed come from the two ints
  Csg_world_timings           csg_timings;
  const auto                  gen_params_now = [&]()
  {
    Csg_gen_params out = csg_gen_params_clamp(gen_params);
    out.room_count     = gen_rooms;
    out.seed           = static_cast<uint32_t>(std::max(gen_seed, 0));
    return out;
  };

  Csg_generated_world         generated;
  {
    Csg_gen_params stub = gen_params_now();
    stub.room_count     = 1;
    stub.levels         = 1;
    generated           = csg_generate_random_world(stub, csg_timings);
  }
  std::vector<qt::Convex_polygon> world = generated.polygons;
  qt::Bsp_options                 bsp_options;
  qt::Bsp_tree                    tree;
  bool                        node_tree_ready = false;
  Bsp_leaf_options            leaf_options;
  leaf_options.balance_weight           = bsp_options.balance_weight;
  qt::Bsp_leaf_tree               leaf_tree = compile_bsp_leaf(world, leaf_options);
  qt::Mesh                        mesh      = qt::build_mesh(world);
  qt::Aabb                    world_box = polygon_bounds(world); // the hover highlight's plane is clipped to this box

  // The leaf mesh: the leaf tree's polygons, grouped per leaf, so each leaf is one range of indices. Rebuilt only when
  // the tree or the colors change (see rebuild_leaf_mesh). Drawing uses the lesson-10 clipped PVS.
  bool                     color_by_leaf   = true;
  bool                     leaf_mesh_dirty = true;
  qt::Mesh                     leaf_mesh;
  std::vector<qt::Index_range> leaf_ranges;             // one range per leaf; the PVS selects a subset each frame
  bool                     lock_render_set = false; // freeze the PVS draw set; collision stays off while locked
  int32_t                  locked_leaf     = -1;
  std::vector<qt::Index_range> locked_visible;
  qt::Pvs_set                  pvs;
  Pvs_calc_stats           pvs_stats;
  size_t                   pvs_rle_bytes        = 0;
  size_t                   pvs_visible_pairs    = 0;
  bool                     pvs_cancel_requested = false;
  std::function<void(const char*, float)> gen_progress;
  bool                     gen_pending          = true;
  qt::Portal_set               portal_set;
  Pvs_portals              pvs_portals;
  int32_t                  debug_one_way_portal = -1; // index into pvs_portals.portals; -1: none
  bool                     draw_portal_possible = false;
  std::vector<qt::Portal>      initial_portals;
  bool                     show_clipped_portals  = false; // app starts with this off each run
  bool                     show_initial_portals  = false;
  int32_t                  shown_portal_tree     = -1; // leaf-tree node whose portals are accented (-1: none)
  int32_t                  shown_portal_look     = -1; // portal under the FPV crosshair (-1: none)
  int32_t                  shown_portal_hover    = -1; // node-tree node of the hovered face (-1: none)
  auto                     upload_portal_overlay = [&](int32_t tree_portal_node, int32_t look_portal, int32_t hover_face_node)
  {
    shown_portal_tree  = tree_portal_node;
    shown_portal_look  = look_portal;
    shown_portal_hover = hover_face_node;
    if (!show_clipped_portals && !show_initial_portals)
    {
      renderer.set_overlay(Overlay_slot::Portals, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Portal_edges, qt::Mesh{});
      renderer.set_glow(qt::Mesh{});
      return;
    }

    qt::Mesh mesh;
    qt::Mesh edges;
    qt::Mesh glow;
    if (show_clipped_portals)
    {
      // Fill plus a blue edge band so the small openings read against the walls.
      for (size_t i = 0; i < portal_set.portals.size(); ++i)
      {
        const qt::Portal&  portal = portal_set.portals[i];
        qt::Convex_polygon poly   = portal.polygon;
        if (static_cast<int32_t>(i) == look_portal)
          poly.color = c_portal_look_color;
        else if (tree_portal_node >= 0 && portal.node == tree_portal_node)
          poly.color = c_portal_tree_color;
        else
          poly.color = c_portal_color;
        const std::vector<qt::Convex_polygon> lifted = overlay_lifted_polygons(poly, portal.plane.normal, c_face_lift_m);
        qt::view::append_mesh(mesh, qt::build_mesh(lifted));
        qt::view::append_mesh(edges, portal_wire_mesh(poly, c_face_lift_m, c_portal_outline_color));
        if (static_cast<int32_t>(i) == look_portal || (tree_portal_node >= 0 && portal.node == tree_portal_node))
          qt::view::append_mesh(glow, portal_wire_mesh(poly, c_face_lift_m, poly.color));
      }
    }

    if (show_initial_portals)
    {
      std::vector<qt::Convex_polygon> polys;
      polys.reserve(initial_portals.size() * 2);
      qt::Plane hover_plane{};
      bool      have_hover_plane = false;
      if (hover_face_node >= 0 && static_cast<size_t>(hover_face_node) < tree.nodes.size())
      {
        hover_plane      = tree.planes[static_cast<size_t>(tree.nodes[static_cast<size_t>(hover_face_node)].plane)];
        have_hover_plane = true;
      }

      for (const qt::Portal& portal : initial_portals)
      {
        qt::Convex_polygon poly                      = portal.polygon;
        poly.color                               = c_portal_initial_color;
        const std::vector<qt::Convex_polygon> lifted = overlay_lifted_polygons(poly, portal.plane.normal, c_face_lift_m);
        polys.insert(polys.end(), lifted.begin(), lifted.end());
        if (have_hover_plane && planes_face_same_(portal.plane, hover_plane))
        {
          qt::view::append_mesh(edges, portal_wire_mesh(poly, c_face_lift_m, c_portal_hover_color));
          qt::view::append_mesh(glow, portal_wire_mesh(poly, c_face_lift_m, c_portal_hover_color));
        }
      }
      qt::view::append_mesh(mesh, qt::build_mesh(polys));
    }
    renderer.set_overlay(Overlay_slot::Portals, mesh);
    renderer.set_overlay(Overlay_slot::Portal_edges, edges, true);
    renderer.set_glow(glow, true);
  };

  World_check world_check;
  std::string world_io_status;
  char        world_path[512] = "/worlds/test_world.pvsb";
#ifndef __EMSCRIPTEN__
  {
    const std::filesystem::path dir = qt::hal::viewer_exe_directory(argc, argv);
    const std::string           p   = dir.empty() ? std::string("test_world.pvsb") : (dir / "test_world.pvsb").string();
    std::snprintf(world_path, sizeof(world_path), "%s", p.c_str());
  }
#endif

  auto rebuild_leaf_mesh = [&](bool calculate = true)
  {
    leaf_mesh       = qt::build_mesh(leaf_polygons(leaf_tree, color_by_leaf));
    leaf_ranges     = leaf_index_ranges(leaf_tree);
    initial_portals = qt::build_initial_portals(leaf_tree, world_box);
    portal_set      = qt::build_portals(leaf_tree, world_box);
    pvs_portals     = make_one_way_portals(portal_set);
    if (calculate)
    {
      pvs_cancel_requested           = false;
      pvs_stats                      = calculate_pvs(pvs_portals,
                                                     [&](const Pvs_progress& progress)
                                                     {
                                  if (gen_progress && progress.portals_total > 0)
                                  {
                                    const float frac =
                                        0.62f + 0.30f * static_cast<float>(progress.portals_done) /
                                                    static_cast<float>(progress.portals_total);
                                    gen_progress("Calculating PVS...", frac);
                                  }
                                  glfwPollEvents();
                                  if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
                                    pvs_cancel_requested = true;
                                  return !pvs_cancel_requested;
                                });
      const Pvs_leaf_output leaf_out = write_leaf_pvs(pvs_portals, leaf_tree.leaves.size());
      pvs                            = leaf_out.decoded;
      pvs_rle_bytes                  = leaf_out.rle.size();
      pvs_stats.pvs_bytes_raw        = pvs.bits.size();
      pvs_stats.pvs_bytes_rle        = pvs_rle_bytes;
    }
    else
    {
      pvs_stats               = {};
      pvs_stats.pvs_bytes_raw = pvs.bits.size();
      pvs_rle_bytes           = 0;
      pvs_stats.pvs_bytes_rle = 0;
    }
    pvs_visible_pairs = 0;
    for (uint32_t a = 0; a < pvs.leaf_count; ++a)
    {
      for (uint32_t b = 0; b < pvs.leaf_count; ++b)
      {
        if (qt::pvs_sees(pvs, a, b))
          ++pvs_visible_pairs;
      }
    }
    for (size_t i = 0; i < leaf_tree.leaves.size(); ++i)
      leaf_tree.leaves[i].pvs_row = static_cast<uint32_t>(i);
    if (debug_one_way_portal >= static_cast<int32_t>(pvs_portals.portals.size()))
      debug_one_way_portal = -1;
    upload_portal_overlay(-1, -1, -1);
    leaf_mesh_dirty = true;
    // Index ranges belong to the old mesh; drop any locked render set.
    lock_render_set = false;
    locked_leaf     = -1;
    locked_visible.clear();
    world_check = validate_compiled_world(leaf_tree, world_box);
  };

  rebuild_leaf_mesh();

  bool                  use_leaf_view       = true;  // draw the leaf tree through the PVS
  bool                  cull_portal_frustum = false; // drop leaves whose portals miss the view cone
  bool                  shown_leaf          = false; // which mesh the GPU holds right now
  bool                  use_bsp_order       = true;
  bool                  mesh_dirty          = true;
  bool                  collide             = true;
  bool                  ssao                = true;
  float                 ssao_radius_m       = 0.55f;
  float                 ssao_bias_m         = 0.03f;
  float                 ssao_strength       = 0.85f;
  std::vector<uint32_t> shown_order;
  std::vector<uint8_t>  highlight_state;
  int32_t               shown_highlight       = -1;
  int32_t               shown_plane           = -1; // node whose plane the overlay holds (-1: none)
  int32_t               shown_face            = -1; // polygon / tree-face key whose fill the overlays hold (-1: none)
  int32_t               shown_face_steps      = 0;  // that outline's width, in 2 mm steps
  int32_t               shown_solid_cell_term = -1; // solid S terminator whose cell is in the Face overlay (-1: none)
  glm::vec3             shown_player_aabb     = glm::vec3(1.0e9f); // last camera.position baked into Face overlay
  qt::Bsp_layout            layout;
  qt::Bsp_tree              leaf_skeleton         = qt::view::leaf_skeleton_from_leaf_tree(leaf_tree);
  qt::Bsp_layout            leaf_layout           = qt::compute_bsp_layout(leaf_skeleton);
  bool                  sort_leaves_painter   = false; // optional: leaf ranges in tree back-to-front order
  Leaf_cull_stats       cull_stats;
  qt::Bsp_tree_view_state     tree_view;
  Bsp_tree_highlight_kind highlight_kind = Bsp_tree_highlight_kind::Portal;
  // Leaf skeleton until the user asks for Node geom; otherwise an open tree window compiles the oracle on Generate.
  qt::Mesh                  overlay_face_scene; // Face slot without the player AABB (AABB is Aux only)
  auto                  invalidate_node_tree = [&]()
  {
    node_tree_ready         = false;
    tree                    = {};
    layout                  = {};
    tree_view.pinned_node   = -1;
    shown_plane             = -1;
    shown_face              = -2;
    shown_order.clear();
    shown_highlight         = -1;
    mesh_dirty              = true;
  };

  auto ensure_node_tree = [&]()
  {
    if (node_tree_ready)
      return;

    tree            = qt::compile_bsp_node(world, bsp_options);
    layout          = qt::compute_bsp_layout(tree);
    node_tree_ready = true;
    mesh_dirty      = true;
  };

  auto                  rebuild_csg_world = [&]()
  {
    auto report = [&](const char* stage, float frac)
    {
      if (gen_progress)
        gen_progress(stage, frac);
    };

    gen_rooms = csg_rooms_clamp_count(gen_rooms);
    if (gen_seed < 0)
      gen_seed = 0;
    gen_params = csg_gen_params_clamp(gen_params);
    using clock = std::chrono::steady_clock;
    generated   = csg_generate_random_world(gen_params_now(), csg_timings, report);
    world       = generated.polygons;
    world_box = polygon_bounds(world);
    invalidate_node_tree();
    leaf_options.balance_weight = bsp_options.balance_weight;
    report("Compiling leaf tree...", 0.45f);
    const auto t_leaf           = clock::now();
    leaf_tree                   = compile_bsp_leaf(world, leaf_options);
    csg_timings.leaf_ms         = std::chrono::duration<float, std::milli>(clock::now() - t_leaf).count();
    csg_timings.leaf_count      = leaf_tree.leaves.size();
    leaf_skeleton               = qt::view::leaf_skeleton_from_leaf_tree(leaf_tree);
    leaf_layout                 = qt::compute_bsp_layout(leaf_skeleton);
    tree_view.pinned_node       = -1;
    shown_plane                 = -1;
    shown_face                  = -2;
    mesh_dirty                  = true;
    rebuild_leaf_mesh();
    csg_timings.portal_ms         = 0.0f;
    csg_timings.pvs_ms            = static_cast<float>(pvs_stats.seconds * 1000.0);
    csg_timings.portal_count      = portal_set.portals.size();
    csg_timings.pvs_visible_pairs = pvs_visible_pairs;
    csg_timings.fragment_count    = world.size();
    csg_timings.sealed            = world_check.ok;
    csg_timings.validate_message  = world_check.message;
    report("Done", 1.0f);
    aux_view.reset_camera(world_box);
  };

  auto apply_loaded_world = [&](qt::Compiled_world loaded, const std::string& src_path)
  {
    leaf_tree = std::move(loaded.tree);
    pvs       = std::move(loaded.pvs);
    world_box = polygon_bounds(leaf_tree.polygons);
    world                 = leaf_tree.polygons;
    invalidate_node_tree();
    leaf_skeleton         = qt::view::leaf_skeleton_from_leaf_tree(leaf_tree);
    leaf_layout           = qt::compute_bsp_layout(leaf_skeleton);
    tree_view.pinned_node = -1;
    shown_plane           = -1;
    shown_face            = -2;
    mesh_dirty            = true;
    rebuild_leaf_mesh(false);
    aux_view.reset_camera(world_box);
    world_io_status = "Loaded " + src_path;
  };

  auto save_compiled_world = [&]()
  {
    qt::Compiled_world cw;
    cw.tree = leaf_tree;
    cw.pvs  = pvs;
    std::string err;
    if (!qt::save_world_file(world_path, cw, err))
      world_io_status = err;
    else
      world_io_status = std::string("Saved ") + world_path;
  };

  auto load_compiled_world = [&]()
  {
    qt::Compiled_world loaded;
    std::string    err;
    if (!qt::load_world_file(world_path, loaded, err))
      world_io_status = err;
    else
      apply_loaded_world(std::move(loaded), world_path);
  };

  Bsp_tree_highlight_kind shown_highlight_kind = highlight_kind;
  glm::vec3               los_target           = generated.look_target;

  auto present_progress = [&](const char* stage, float frac)
  {
#ifdef __EMSCRIPTEN__
    emscripten_sleep(0);
#endif
    qt::hal::Viewer_swapchain swapchain;
    const qt::hal::Viewer_frame_status frame_status = qt::hal::viewer_frame_begin(swapchain);
    if (frame_status != qt::hal::Viewer_frame_status::Ok)
      return;

    qt::hal::viewer_sync_renderer_depth(renderer, swapchain.width, swapchain.height);

    ImGui::OpenPopup("Generating world");
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Generating world", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings))
    {
      ImGui::TextUnformatted(stage);
      ImGui::ProgressBar(std::clamp(frac, 0.0f, 1.0f), ImVec2(320.0f, 0.0f));
      ImGui::TextDisabled("Esc cancels PVS. Generate keeps going until PVS.");
      ImGui::EndPopup();
    }
    ImGui::Render();

    WGPUCommandEncoderDescriptor enc_desc = {};
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(qt::hal::viewer_platform().device, &enc_desc);
    WGPURenderPassColorAttachment ui_color = {};
    ui_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    ui_color.loadOp                        = WGPULoadOp_Clear;
    ui_color.storeOp                       = WGPUStoreOp_Store;
    ui_color.clearValue                    = {0.08f, 0.09f, 0.11f, 1.0f};
    ui_color.view                          = swapchain.texture_view;
    WGPURenderPassDescriptor ui_desc       = {};
    ui_desc.colorAttachmentCount           = 1;
    ui_desc.colorAttachments               = &ui_color;
    WGPURenderPassEncoder pass             = wgpuCommandEncoderBeginRenderPass(encoder, &ui_desc);
    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBufferDescriptor cmd_desc = {};
    WGPUCommandBuffer           cmd      = wgpuCommandEncoderFinish(encoder, &cmd_desc);

    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);

    qt::hal::viewer_submit_frame(cmd);
    qt::hal::viewer_present_frame();
    qt::hal::viewer_release_swapchain(swapchain);
  };

  auto last_progress_at = std::chrono::steady_clock::time_point{};
  gen_progress          = [&](const char* stage, float frac)
  {
    const auto now = std::chrono::steady_clock::now();
    if (frac < 0.999f && last_progress_at.time_since_epoch().count() != 0 &&
        (now - last_progress_at) < std::chrono::milliseconds(80))
      return;

    last_progress_at = now;
    present_progress(stage, frac);
  };

  qt::Camera camera;
  auto       spawn_player = [&]()
  {
    camera.position  = generated.spawn; // first room; face an opening when the leaf has a portal
    camera.yaw_rad   = 0.0f;
    camera.pitch_rad = 0.0f;
    los_target       = generated.look_target;

    const int32_t leaf = qt::bsp_find_leaf(leaf_tree, camera.position);
    if (leaf < 0 || static_cast<size_t>(leaf) >= portal_set.by_leaf.size())
      return;

    const std::vector<uint32_t>& ids = portal_set.by_leaf[static_cast<size_t>(leaf)];
    int                          best      = -1;
    float                        best_area = 0.0f;
    for (uint32_t id : ids)
    {
      if (id >= portal_set.portals.size())
        continue;

      const float area = portal_set.portals[id].polygon.area();
      if (best < 0 || area > best_area)
      {
        best      = static_cast<int>(id);
        best_area = area;
      }
    }

    if (best < 0)
      return;

    const qt::Convex_polygon& poly = portal_set.portals[static_cast<size_t>(best)].polygon;
    if (poly.vertices.size() < 3)
      return;

    glm::vec3 center(0.0f);
    for (const glm::vec3& v : poly.vertices)
      center += v;

    center /= static_cast<float>(poly.vertices.size());
    camera.look_at(center);
  };

  spawn_player();
  aux_view.reset_camera(world_box);
  Draw_options draw_opts;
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


  const qt::ui::Earth_pivot_pick_fn earth_pick_pivot = qt::ui::earth_pick_pivot_tree_fn(tree, earth, *io, &node_tree_ready);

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
      cull_portal_frustum            = prefs.cull_portal_frustum;
      use_bsp_order                  = prefs.use_bsp_order;
      draw_opts.back_face_cull       = prefs.back_face_cull;
      draw_opts.edges                = prefs.edges;
      draw_opts.lighting             = prefs.lighting;
      draw_opts.depth_test           = prefs.depth_test;
      draw_opts.grid                 = prefs.grid;
      ssao                           = prefs.ssao;
      ssao_radius_m                  = prefs.ssao_radius_m;
      ssao_bias_m                    = prefs.ssao_bias_m;
      ssao_strength                  = prefs.ssao_strength;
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
      aux_view.show_active_portals() = prefs.aux_show_active_portals;
      aux_view.portal_edge_px()      = prefs.aux_portal_edge_px;
      aux_view.show_hidden_leaves()          = prefs.aux_show_hidden_leaves;
      aux_view.hidden_leaf_alpha()            = prefs.aux_hidden_leaf_alpha;
      aux_view.hidden_leaf_color()            = prefs.aux_hidden_leaf_color;
      aux_view.show_hidden_leaf_outlines()    = prefs.aux_show_hidden_leaf_outlines;
      aux_view.hidden_leaf_outline_color()    = prefs.aux_hidden_leaf_outline_color;
      aux_view.hidden_leaf_outline_px()       = prefs.aux_hidden_leaf_outline_px;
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
      c_camera_line_color            = prefs.color_camera_line;
      c_active_portal_color          = prefs.color_active_portal;
      c_portal_color                 = prefs.color_portal;
      c_portal_tree_color            = prefs.color_portal_tree;
      c_portal_look_color            = prefs.color_portal_look;
      c_portal_initial_color         = prefs.color_portal_initial;
      c_portal_hover_color           = prefs.color_portal_hover;
      c_portal_outline_color         = prefs.color_portal_outline;
      c_portal_outline_thickness     = prefs.portal_outline_thickness;
      c_portal_outline_unit          = prefs.portal_outline_unit;
      c_active_edge_color            = prefs.color_active_edge;
      c_active_miss_color            = prefs.color_active_miss;
      c_active_miss_edge             = prefs.color_active_miss_edge;
      rebuild_leaf_mesh();
      upload_portal_overlay(-1, -1, -1);
    }
  }
#endif

#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_BEGIN
#else
  while (!glfwWindowShouldClose(window))
#endif
  {
    glfwPollEvents();
    if (gen_pending)
    {
      rebuild_csg_world();
      spawn_player();
      earth.orbit_pivot = world_box.center();
      gen_pending       = false;
    }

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
    // L toggles a frozen PVS render set (and forces collision off while locked).
    const bool l_down = qt::ui::viewer_key_down(window, GLFW_KEY_L);
    if (l_down && !l_was_down && !io->WantTextInput)
    {
      lock_render_set = !lock_render_set;
      if (lock_render_set)
      {
        locked_leaf    = qt::bsp_find_leaf(leaf_tree, camera.position);
        locked_visible = leaf_ranges_visible(leaf_ranges, pvs, locked_leaf);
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
    menu.save_world        = [&]() { save_compiled_world(); };
    menu.load_world        = [&]() { load_compiled_world(); };
    qt::ui::viewer_draw_main_menu(menu);

    qt::ui::Viewer_camera_panel camera_panel;
    camera_panel.fly_speed_max = 75.0f;
    camera_panel.collide         = &collide;
    camera_panel.show_aux_help   = true;
    camera_panel.collide_disabled = &lock_render_set;
    camera_panel.collide_tooltip =
        "Detect walls with the leaf tree and slide along them instead of passing through.\n"
        "Only in FPV (Camera mode). Off while the render set is locked (L).";
    camera_panel.lock_help = "L locks the current PVS render set (collision off until unlocked)";
    qt::ui::viewer_draw_camera_panel(camera_open, camera, earth, window, mouse_captured, last_cursor_x,
                                   last_cursor_y, camera_panel);

    qt::ui::Viewer_ssao_panel ssao_panel;
    ssao_panel.enabled  = &ssao;
    ssao_panel.radius_m = &ssao_radius_m;
    ssao_panel.bias_m   = &ssao_bias_m;
    ssao_panel.strength = &ssao_strength;
    qt::ui::viewer_draw_render_panel(render_open, draw_opts, renderer, clear_color, &ssao_panel);

    qt::ui::viewer_begin_world_window(*io);
    ImGui::SeparatorText("CSG world");
    ImGui::TextDisabled("Seeded rooms and corridors carved from brushes, then compiled.");
    ImGui::SliderInt("Rooms", &gen_rooms, c_csg_rooms_min, c_csg_rooms_max);
    ImGui::InputInt("Seed", &gen_seed);
    if (ImGui::TreeNodeEx("Generator parameters", ImGuiTreeNodeFlags_DefaultOpen))
    {
      ImGui::SliderFloat("Room size min (m)", &gen_params.room_min_m, c_csg_room_size_lo, c_csg_room_size_hi, "%.2f");
      ImGui::SliderFloat("Room size max (m)", &gen_params.room_max_m, c_csg_room_size_lo, c_csg_room_size_hi, "%.2f");
      ImGui::SliderFloat("Hall length min (m)", &gen_params.hall_len_min_m, c_csg_hall_len_lo, c_csg_hall_len_hi, "%.2f");
      ImGui::SliderFloat("Hall length max (m)", &gen_params.hall_len_max_m, c_csg_hall_len_lo, c_csg_hall_len_hi, "%.2f");
      ImGui::SliderFloat("Hall width (m)", &gen_params.hall_width_m, c_csg_hall_width_lo, c_csg_hall_width_hi, "%.2f");
      ImGui::SliderFloat("Room height (m)", &gen_params.room_height_m, c_csg_room_height_lo, c_csg_room_height_hi, "%.2f");
      ImGui::SliderFloat("Hall height (m)", &gen_params.hall_height_m, 1.85f, c_csg_room_height_hi - 0.25f, "%.2f");
      ImGui::SeparatorText("Depth (stairs)");
      ImGui::SliderInt("Levels", &gen_params.levels, 1, c_csg_levels_max);
      ImGui::SliderFloat("Level rise (m)", &gen_params.level_rise_m, c_csg_level_rise_lo, c_csg_level_rise_hi, "%.2f");
      ImGui::SliderFloat("Stair chance", &gen_params.stair_chance, 0.0f, 1.0f, "%.2f");
      ImGui::SliderFloat("Step rise (m)", &gen_params.step_rise_m, c_csg_step_rise_lo, c_csg_step_rise_hi, "%.2f");
      ImGui::SliderFloat("Step run (m)", &gen_params.step_run_m, c_csg_step_run_lo, c_csg_step_run_hi, "%.2f");
      {
        const char* ceilings[] = {"Sloped", "Flat roof", "Random"};
        ImGui::Combo("Stair ceiling", &gen_params.stair_ceiling, ceilings, 3);
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Over a staircase: a sloped plane parallel to the stairs, a flat roof at the upper\n"
                            "landing's ceiling height, or one of the two at random per staircase.");
      }
      ImGui::TextDisabled("Rooms on other levels are joined by a staircase in the hall; with Levels > 1 halls");
      ImGui::TextDisabled("keep at least one staircase length between rooms.");
      if (ImGui::Button("Reset generator"))
        gen_params = Csg_gen_params{};

      ImGui::SameLine();
      ImGui::TextDisabled("Applied on Generate / New seed.");
      ImGui::TreePop();
    }
    ImGui::BeginDisabled(gen_pending);
    if (ImGui::Button("Generate CSG world"))
      gen_pending = true;

    ImGui::SameLine();
    if (ImGui::Button("New seed"))
    {
      gen_seed += 1;
      gen_pending = true;
    }
    ImGui::EndDisabled();
    ImGui::Text("Levels used %d  staircases %d", generated.level_count, generated.stair_count);
    ImGui::Text("Brush %.2f ms  clip %.2f ms  faces %zu", csg_timings.brush_ms, csg_timings.clip_ms,
                csg_timings.fragment_count);
    ImGui::Text("CSG compile leaf %.2f ms  portal %.2f ms  PVS %.2f ms", csg_timings.leaf_ms, csg_timings.portal_ms,
                csg_timings.pvs_ms);
    ImGui::Text("CSG leaves %zu  portals %zu  PVS pairs %zu  sealed %s", csg_timings.leaf_count, csg_timings.portal_count,
                csg_timings.pvs_visible_pairs, csg_timings.sealed ? "yes" : "no");
    if (!csg_timings.sealed)
      ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", csg_timings.validate_message.c_str());
    ImGui::Separator();
    if (use_leaf_view)
      ImGui::Text("Leaf polygons: %zu  Triangles: %zu", leaf_tree.polygons.size(), leaf_mesh.triangle_indices.size() / 3);
    else
    {
      const size_t polygon_count = use_bsp_order ? tree.polygons.size() : world.size();
      ImGui::Text("Polygons: %zu  Triangles: %zu", polygon_count, mesh.triangle_indices.size() / 3);
    }
    ImGui::Separator();

    // Which tree is drawn. The leaf tree is the default; the node tree is the oracle and the painter's order when built.
    if (ImGui::Checkbox("Draw the leaf tree (PVS leaves)", &use_leaf_view))
    {
      if (!use_leaf_view)
        ensure_node_tree();
    }

    if (ImGui::Checkbox("Color by leaf", &color_by_leaf))
      rebuild_leaf_mesh();

    if (use_leaf_view)
    {
      ImGui::TextDisabled("Leaves are convex, so the depth test alone orders them. No sorting is needed.");
      ImGui::Checkbox("Sort leaves back-to-front (translucent)", &sort_leaves_painter);
      ImGui::Checkbox("Portal frustum cull", &cull_portal_frustum);
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Keep a leaf only if it is the camera leaf (or the locked PVS leaf) or at least one\n"
                          "of its portals meets the view cone (sides and far; near is ignored so a close\n"
                          "doorway still counts). Off by default. Not a portal-chain clip.");
    }

    // Solid node BSP tree (lesson 04): compile stats, painter's order, and the oracle line of sight.
    ImGui::Separator();
    ImGui::Text("Solid node BSP tree");
    if (ImGui::SliderFloat("Balance weight (both trees)", &bsp_options.balance_weight, 0.0f, 4.0f))
    {
      tree                        = qt::compile_bsp_node(world, bsp_options);
      layout                      = qt::compute_bsp_layout(tree);
      node_tree_ready             = true;
      tree_view.pinned_node       = -1; // node numbers belong to the old tree
      shown_plane                 = -1; // so the overlays are rebuilt from the new tree
      shown_face                  = -2;
      mesh_dirty                  = true;
      leaf_options.balance_weight = bsp_options.balance_weight;
      leaf_tree                   = compile_bsp_leaf(world, leaf_options);
      leaf_skeleton               = qt::view::leaf_skeleton_from_leaf_tree(leaf_tree);
      leaf_layout                 = qt::compute_bsp_layout(leaf_skeleton);
      rebuild_leaf_mesh();
    }

    if (!node_tree_ready)
    {
      ImGui::TextDisabled("Node oracle not built yet (skipped on Generate).");
      if (ImGui::Button("Build node oracle"))
        ensure_node_tree();
    }
    else
    {
      ImGui::Text("Nodes %zu  depth %u  splits %zu", tree.stats.node_count, tree.stats.max_depth, tree.stats.split_count);
      ImGui::Text("Polygons %zu -> %zu after splitting", tree.stats.polygons_in, tree.stats.polygons_out);
      ImGui::Text("Terminators: %zu empty, %zu solid", tree.stats.empty_terminators, tree.stats.solid_terminators);
      ImGui::Checkbox("Draw in BSP back-to-front order", &use_bsp_order);
      ImGui::Checkbox("Depth test", &draw_opts.depth_test);
      ImGui::TextDisabled("Turn the depth test off to see painter's order alone (node view only)");
      ImGui::Text("Camera is in %s space (node tree)", qt::classify_point_solid(tree, camera.position) ? "SOLID" : "empty");
      ImGui::DragFloat3("Line-of-sight target (m)", &los_target.x, 0.05f);
      ImGui::Text("Line of sight to target: node tree %s",
                  qt::line_of_sight_clear(tree, camera.position, los_target) ? "clear" : "BLOCKED");
    }

    // Solid leaf tree plus clipped portals and the lesson-09 PVS (one-way flood, no clipping yet).
    ImGui::Separator();
    ImGui::Text("Solid leaf tree");
    ImGui::Text("Leaves %zu  nodes %zu  depth %u", leaf_tree.stats.leaf_count, leaf_tree.stats.node_count,
                leaf_tree.stats.max_depth);
    ImGui::Text("Polygons %zu -> %zu after splitting", leaf_tree.stats.polygons_in, leaf_tree.stats.polygons_out);
    ImGui::Text("Portals: %zu clipped  (%zu one-way)  (%zu initial oversized)", portal_set.portals.size(),
                pvs_portals.portals.size(), initial_portals.size());
    if (ImGui::Checkbox("Show clipped portals", &show_clipped_portals))
      upload_portal_overlay(shown_portal_tree, shown_portal_look, shown_portal_hover);

    ImGui::SameLine();
    if (ImGui::Checkbox("Show initial portals", &show_initial_portals))
      upload_portal_overlay(shown_portal_tree, shown_portal_look, shown_portal_hover);
    ImGui::TextDisabled("Clipped = cyan fills with white edges at openings. Initial = purple sheets.");
    {
      int       dbg       = debug_one_way_portal;
      const int portal_hi = pvs_portals.portals.empty() ? -1 : static_cast<int>(pvs_portals.portals.size()) - 1;
      if (ImGui::SliderInt("Debug one-way portal", &dbg, -1, portal_hi))
        debug_one_way_portal = dbg;
      ImGui::Checkbox("Draw that portal's possible leaves", &draw_portal_possible);
      if (debug_one_way_portal >= 0 && static_cast<size_t>(debug_one_way_portal) < pvs_portals.portals.size())
      {
        const Portal_vis& pv = pvs_portals.portals[static_cast<size_t>(debug_one_way_portal)];
        ImGui::Text("Owner leaf %d -> neighbor %d  possible %d  actual bits set", pv.owner_leaf, pv.neighbor_leaf,
                    pv.might_see_count);
        std::vector<uint32_t> poss;
        for (size_t leaf = 0; leaf < leaf_tree.leaves.size(); ++leaf)
        {
          if (qt::pvs_get_bit(pv.possible, leaf))
            poss.push_back(static_cast<uint32_t>(leaf));
        }
        ImGui::Text("Possible leaves (%zu):", poss.size());
        for (uint32_t leaf : poss)
          ImGui::Text("  %u%s", leaf, qt::pvs_get_bit(pv.actual, leaf) ? " (actual)" : "");
      }
    }
    const int32_t camera_leaf = qt::bsp_find_leaf(leaf_tree, camera.position);
    if (camera_leaf >= 0)
      ImGui::Text("Camera leaf: %d (empty space)", camera_leaf);
    else
      ImGui::Text("Camera leaf: none (SOLID space; nothing is drawn)");
    {
      std::vector<uint32_t> visible;
      if (lock_render_set)
      {
        if (locked_leaf >= 0)
          qt::pvs_visible_leaves(pvs, static_cast<uint32_t>(locked_leaf), visible);
        ImGui::Text("PVS locked: %zu of %zu leaves (from leaf %d)", visible.size(), leaf_tree.leaves.size(), locked_leaf);
      }
      else
      {
        if (camera_leaf >= 0)
          qt::pvs_visible_leaves(pvs, static_cast<uint32_t>(camera_leaf), visible);
        ImGui::Text("PVS draws %zu of %zu leaves", visible.size(), leaf_tree.leaves.size());
      }
      ImGui::Text("Cull: PVS %zu  frustum %zu  portal %zu  drawn %zu", cull_stats.pvs_count, cull_stats.frustum_count,
                  cull_stats.portal_count, cull_stats.portal_count);
      ImGui::Text("PVS compile: %.3f s  portals %zu/%zu%s", pvs_stats.seconds, pvs_stats.portals_processed,
                  pvs_stats.portals_total, pvs_stats.cancelled ? " (cancelled)" : "");
      ImGui::Text("PVS size: %zu raw bytes, %zu RLE bytes", pvs_stats.pvs_bytes_raw, pvs_stats.pvs_bytes_rle);
      const size_t all_pairs = leaf_tree.leaves.size() * leaf_tree.leaves.size();
      ImGui::Text("PVS pairs: %zu of %zu (all-ones would be %zu)", pvs_visible_pairs, all_pairs, all_pairs);
    }
    if (camera_leaf >= 0 && static_cast<size_t>(camera_leaf) < portal_set.by_leaf.size())
    {
      const std::vector<uint32_t>& leaf_ports = portal_set.by_leaf[static_cast<size_t>(camera_leaf)];
      ImGui::Text("Camera leaf portals: %zu", leaf_ports.size());
      for (uint32_t pi : leaf_ports)
      {
        const qt::Portal& p     = portal_set.portals[pi];
        const int32_t other = (p.leaf_a == camera_leaf) ? p.leaf_b : p.leaf_a;
        ImGui::Text("  portal %u -> leaf %d", pi, other);
      }
    }
    ImGui::Text("Line of sight to target: leaf tree %s",
                qt::line_of_sight_clear(leaf_tree, camera.position, los_target) ? "clear" : "BLOCKED");
    {
      const bool was_locked = lock_render_set;
      if (ImGui::Checkbox("Lock render set (L)", &lock_render_set))
      {
        if (lock_render_set && !was_locked)
        {
          locked_leaf    = qt::bsp_find_leaf(leaf_tree, camera.position);
          locked_visible = leaf_ranges_visible(leaf_ranges, pvs, locked_leaf);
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
          ImGui::TextDisabled("Frozen PVS from leaf %d (%zu ranges); fly freely", locked_leaf, locked_visible.size());
        else
          ImGui::TextDisabled("Locked with empty set (camera was in solid)");
      }
    }

    ImGui::Separator();
    ImGui::Text("Compiled world file");
    ImGui::InputText("Path", world_path, sizeof(world_path));
    if (ImGui::Button("Save world"))
      save_compiled_world();

    ImGui::SameLine();
    if (ImGui::Button("Load world"))
      load_compiled_world();

    if (!world_io_status.empty())
      ImGui::TextWrapped("%s", world_io_status.c_str());

    if (!world_check.ok)
      ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.3f, 1.0f), "%s", world_check.message.c_str());
    else
      ImGui::TextDisabled("Validate: sealed and legal");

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

        changed |= ImGui::ColorEdit3("Camera lines", &c_camera_line_color.x, ImGuiColorEditFlags_NoAlpha);
        ImGui::SeparatorText("Portals");
        changed |= ImGui::ColorEdit3("Active portals", &c_active_portal_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Active portal edges", &c_active_edge_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Active portals (miss view)", &c_active_miss_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Active portal miss edges", &c_active_miss_edge.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Clipped portals", &c_portal_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Clipped portal edges", &c_portal_outline_color.x, ImGuiColorEditFlags_NoAlpha);
        ImGui::SetNextItemWidth(160.0f);
        ImGui::SliderFloat("Thickness", &c_portal_outline_thickness, 0.5f, 8.0f, "%.1f");
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Portal edge width. Pixels are framebuffer pixels; points scale with the window.");

        ImGui::SameLine();
        ImGui::SetNextItemWidth(90.0f);
        ImGui::Combo("##portal_outline_unit", &c_portal_outline_unit, "Pixels\0Points\0");
        changed |= ImGui::ColorEdit3("Portal (tree)", &c_portal_tree_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Portal (look)", &c_portal_look_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Initial portals", &c_portal_initial_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Portal (hover)", &c_portal_hover_color.x, ImGuiColorEditFlags_NoAlpha);
        ImGui::SeparatorText("Portal screen door");
        Door_options& door = renderer.door_options();
        ImGui::SliderFloat("Portal opacity", &door.portal_alpha, 0.0f, 1.0f);
        ImGui::SliderFloat("Active portal opacity", &door.active_alpha, 0.0f, 1.0f);
        ImGui::SliderInt("Door cell (px)", &door.cell_px, 1, 8);
        ImGui::Combo("Door pattern", &door.pattern, "Bayer 4x4\0Checker\0Bars\0");
        if (ImGui::Button("Reset door"))
          door = Door_options{};

        ImGui::SeparatorText("Highlight glow");
        changed |= ImGui::Checkbox("Highlight glow", &qt::view::c_bloom_enabled);
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("Bloom the highlighted portal wires, the face outline, and Aux active portal edges.");

        ImGui::BeginDisabled(!qt::view::c_bloom_enabled);
        ImGui::SetNextItemWidth(160.0f);
        changed |= ImGui::SliderFloat("Glow intensity", &qt::view::c_bloom_intensity, 0.0f, 3.0f, "%.2f");
        ImGui::SetNextItemWidth(160.0f);
        changed |= ImGui::SliderFloat("Glow radius", &qt::view::c_bloom_radius_px, 1.0f, 24.0f, "%.1f px");
        ImGui::EndDisabled();

        if (ImGui::Button("Reset"))
        {
          c_plane_color          = c_def_plane_color;
          c_face_color           = c_def_face_color;
          c_outline_color        = c_def_outline_color;
          c_solid_cell_color     = c_def_solid_cell_color;
          c_player_aabb_color    = c_def_player_aabb_color;
          c_frustum_color        = c_def_frustum_color;
          aux_view.show_frustum_fill()      = true;
          aux_view.show_frustum_wireframe() = true;
          aux_view.frustum_alpha()          = c_def_frustum_alpha;
          c_camera_line_color    = c_def_camera_line_color;
          c_active_portal_color  = c_def_active_portal_color;
          c_portal_color         = c_def_portal_color;
          c_portal_tree_color    = c_def_portal_tree_color;
          c_portal_look_color    = c_def_portal_look_color;
          c_portal_initial_color = c_def_portal_initial_color;
          c_portal_hover_color   = c_def_portal_hover_color;
          c_portal_outline_color     = c_def_portal_outline_color;
          c_portal_outline_thickness = c_def_portal_outline_thickness;
          c_portal_outline_unit      = c_def_portal_outline_unit;
          c_active_edge_color    = c_def_active_edge_color;
          c_active_miss_color    = c_def_active_miss_color;
          c_active_miss_edge     = c_def_active_miss_edge;
          qt::view::c_bloom_enabled   = qt::view::c_def_bloom_enabled;
          qt::view::c_bloom_intensity = qt::view::c_def_bloom_intensity;
          qt::view::c_bloom_radius_px = qt::view::c_def_bloom_radius_px;
          changed                = true;
        }

        if (changed)
        {
          shown_plane       = -1;
          shown_face        = -2;
          shown_player_aabb = glm::vec3(1.0e9f);
          upload_portal_overlay(shown_portal_tree, shown_portal_look, shown_portal_hover);
        }
      }
      ImGui::End();
    }

    // The tree window: node-tree geom highlight, or the leaf-tree skeleton when highlighting portals.
    const float                aspect    = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const glm::mat4            view_proj = camera.projection(aspect) * camera.view();
    const bool portal_hl = highlight_kind == Bsp_tree_highlight_kind::Portal;
    // Node geom (and the node-view draw path) need the oracle. Portal mode uses the leaf skeleton.
    if (!use_leaf_view || (tree_view.open && !portal_hl))
      ensure_node_tree();
    const qt::Bsp_tree&            ui_tree   = portal_hl ? leaf_skeleton : tree;
    const qt::Bsp_layout&          ui_layout = portal_hl ? leaf_layout : layout;
    std::vector<qt::Bsp_path_step> camera_path;
    const int32_t              camera_terminator = qt::bsp_find_path(ui_tree, camera.position, camera_path);
    std::vector<uint8_t>       in_view;
    qt::bsp_nodes_in_view(ui_tree, view_proj, camera.position, in_view);

    qt::Bsp_tree_view_frame tree_frame;
    tree_frame.tree              = &ui_tree;
    tree_frame.layout            = &ui_layout;
    tree_frame.camera_path       = &camera_path;
    tree_frame.camera_terminator = camera_terminator;
    tree_frame.in_view           = &in_view;
    tree_frame.eye               = camera.position;

    // Picking: with the mouse free (not in fly mode) and not over any ImGui window, the face under the cursor names
    // the node that owns it, and the tree window marks that node. Over a window ImGui wants the mouse, so this never
    // competes with hovering a node in the tree. Face pick uses the node oracle when it is built.
    const qt::Bsp_pick pick = qt::ui::viewer_hover_pick(tree, *io, mouse_captured, view_proj, node_tree_ready);
    if (!portal_hl)
      tree_frame.picked_node = pick.node;
    const char*           hover_help =
        (highlight_kind == Bsp_tree_highlight_kind::Portal) ? c_bsp_tree_help_portal : c_bsp_tree_help_node;
    Bsp_tree_highlight_ui highlight_ui;
    highlight_ui.kind            = &highlight_kind;
    highlight_ui.pinned_node     = &tree_view.pinned_node;
    highlight_ui.hover_help      = &hover_help;
    tree_frame.after_legend      = draw_bsp_tree_highlight_radios_;
    tree_frame.after_legend_user = &highlight_ui;
    tree_frame.hover_help        = &hover_help;
    const int32_t highlight = qt::draw_bsp_tree_window(tree_view, tree_frame);

    // Switching highlight kind clears the other mode's 3D cues so plane and portal accents cannot fight.
    if (highlight_kind != shown_highlight_kind)
    {
      shown_highlight_kind = highlight_kind;
      shown_plane          = -1;
      shown_highlight      = -2; // force a node-mesh rebuild without the old tint
      mesh_dirty           = true;
      if (portal_hl)
        renderer.set_overlay(Overlay_slot::Plane, qt::Mesh{});
    }

    // Solid S hover: optional parent-face and solid-cell annotations (BSP tree options checkboxes).
    const bool over_solid_term =
        tree_view.hovered_terminator >= 0 && ui_layout.terminators[static_cast<size_t>(tree_view.hovered_terminator)].solid;
    const bool annotate_faces = !over_solid_term || tree_view.annotate_solid_faces;
    const bool annotate_cell  = over_solid_term && tree_view.annotate_solid_cell;
    const bool tree_faces     = !portal_hl && highlight >= 0 && annotate_faces;
    const bool want_plane     = tree_faces; // parent plane rides with parent-face annotate

    // Node-geom mode: the hovered (or pinned) node's splitting plane. Portal mode accents that node's portal instead.
    const int32_t plane_node = want_plane ? highlight : -1;
    if (!portal_hl && plane_node != shown_plane)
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

    // FPV: the portal under the crosshair (screen center). Free mouse keeps look accent cleared.
    int32_t look_portal = -1;
    if (mouse_captured && show_clipped_portals && !portal_set.portals.empty())
    {
      const qt::Bsp_pick_ray ray = qt::bsp_screen_ray(view_proj, 0.0f, 0.0f);
      look_portal            = qt::pick_portal(portal_set.portals, ray.origin, ray.direction, nullptr);
    }
    // Tree "Portal" mode accents every portal that started on the hovered leaf-tree node (Portal::node).
    const int32_t tree_portal_node = (portal_hl && highlight >= 0) ? highlight : -1;
    const int32_t hover_face_node = (pick.polygon >= 0) ? pick.node : -1;
    if (tree_portal_node != shown_portal_tree || look_portal != shown_portal_look || hover_face_node != shown_portal_hover)
      upload_portal_overlay(tree_portal_node, look_portal, hover_face_node);

    // Faces: tree-node / solid-S annotate wins over free-mouse pick. face_id < -1 encodes "tree node N" as (-2 - N).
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
        const qt::Bsp_layout_terminator& term = ui_layout.terminators[static_cast<size_t>(cell_term)];
        std::vector<qt::Bsp_path_step>   path;
        if (qt::bsp_path_to_terminator(ui_tree, term.parent, term.is_back, path))
          qt::view::append_mesh(faces, solid_cell_overlay_mesh(ui_tree, path, world_box, c_solid_cell_color, c_face_lift_m));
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
      ensure_node_tree();
      // The geom highlight needs the tree's own (split) polygons, so it only applies in BSP order + Node geom mode.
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

    // Second pane: same mesh / PVS set / overlays as the main view; Earth navigation only (not in FPV).
    aux_view.follow(camera.position);
    const bool aux_nav = !mouse_captured;
    if (use_leaf_view)
      aux_view.draw_gui("Aux view", aux_nav, qt::ui::earth_pick_pivot_aux_polygons_fn(aux_view, leaf_tree.polygons));
    else
      aux_view.draw_gui("Aux view", aux_nav, qt::ui::earth_pick_pivot_aux_fn(aux_view, tree, &node_tree_ready));

    const glm::vec3 position_before = camera.position;
    qt::ui::viewer_apply_earth_and_camera(earth, camera, window, aspect_input, mouse_captured, last_cursor_x,
                                          last_cursor_y, earth_pick_pivot, *io, cam_input);
    // Collision only in FPV: Earth orbit sits on a sphere and should not slide off the pivot.
    if (mouse_captured && collide && !lock_render_set)
      camera.position = qt::view::slide_move_solid(leaf_tree, position_before, camera.position, qt::view::Player_body::camera_radius_m);


    qt::ui::earth_nav_draw_feedback(earth, camera, aspect_input, mouse_captured);

    // Crosshair at the viewport center while the mouse is captured (FPS mode), drawn above all ImGui windows.
    qt::hal::viewer_draw_fpv_crosshair(mouse_captured);
    ImGui::Render();

    renderer.set_portal_wire_px(portal_outline_stroke_px(qt::hal::viewer_platform().imgui_scale));
    renderer.set_hidden_leaf_wire_px(aux_view.hidden_leaf_outline_px());
    renderer.set_active_portal_wire_px(aux_view.portal_edge_px());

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

    // Same leaf set the main camera sees (not the aux eye): the aux pane shows what the main view is drawing.
    Draw_options leaf_opts = draw_opts;
    leaf_opts.depth_test   = true;
    std::vector<qt::Index_range>                 visible_storage;
    const std::vector<qt::Index_range>*          visible_ptr = nullptr;
    std::array<qt::Plane, qt::c_frustum_plane_count> frustum{};
    if (use_leaf_view)
    {
      frustum                = qt::frustum_planes(view_proj);
      const int32_t pvs_leaf = lock_render_set ? locked_leaf : camera_leaf;
      if (draw_portal_possible && debug_one_way_portal >= 0 &&
          static_cast<size_t>(debug_one_way_portal) < pvs_portals.portals.size())
      {
        const Portal_vis& pv = pvs_portals.portals[static_cast<size_t>(debug_one_way_portal)];
        cull_stats           = {};
        for (size_t leaf = 0; leaf < leaf_ranges.size(); ++leaf)
        {
          if (!qt::pvs_get_bit(pv.possible, leaf))
            continue;

          ++cull_stats.pvs_count;
          if (leaf < leaf_tree.leaves.size() &&
              qt::aabb_in_frustum(leaf_tree.leaves[leaf].bounds, frustum))
          {
            visible_storage.push_back(leaf_ranges[leaf]);
            ++cull_stats.frustum_count;
          }
        }
        visible_ptr = &visible_storage;
      }
      else
      {
        visible_storage = leaf_ranges_visible_frustum(leaf_ranges, pvs, pvs_leaf, leaf_tree, frustum, &cull_stats);
        visible_ptr     = &visible_storage;
      }
      if (cull_portal_frustum)
      {
        visible_storage =
            leaf_ranges_keep_portal_frustum(visible_storage, leaf_ranges, portal_set, camera_leaf, pvs_leaf, frustum);
        cull_stats.portal_count = visible_storage.size();
      }
      else
        cull_stats.portal_count = visible_storage.size();
      visible_ptr = &visible_storage;
      if (sort_leaves_painter && !visible_storage.empty())
      {
        std::vector<uint32_t> order;
        qt::bsp_leaves_back_to_front(leaf_tree, camera.position, order);
        std::vector<uint8_t> keep(leaf_ranges.size(), 0);
        for (const qt::Index_range& range : visible_storage)
        {
          for (size_t i = 0; i < leaf_ranges.size(); ++i)
          {
            if (leaf_ranges[i].first == range.first && leaf_ranges[i].count == range.count)
              keep[i] = 1;
          }
        }
        visible_storage.clear();
        for (uint32_t leaf : order)
        {
          if (leaf < keep.size() && keep[leaf] != 0)
            visible_storage.push_back(leaf_ranges[leaf]);
        }
      }
    }

    if (!aux_view.open())
    {
      renderer.set_overlay(Overlay_slot::Hidden_leaves, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Active_portals, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Frustum, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Frustum_edges, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Active_portal_edges, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Hidden_leaf_edges, qt::Mesh{});
    }
    else
    {
      // Aux only: the main camera sits inside this volume, so the same mesh would fill the scene pass.
      const qt::Aabb player_box = qt::view::player_standing_aabb(camera.position);
      qt::Mesh faces_aux = overlay_face_scene;
      qt::view::append_mesh(faces_aux, aabb_overlay_mesh(player_box, c_player_aabb_color));
      renderer.set_overlay(Overlay_slot::Face, faces_aux, false);
      qt::Mesh camera_lines = aabb_outline_mesh(player_box, c_camera_line_color, 1.0f);
      if (aux_view.show_frustum() && aux_view.show_frustum_wireframe())
        qt::view::append_mesh(camera_lines, frustum_outline_mesh(view_proj, c_camera_line_color, aux_view.camera().position));

      if (aux_view.show_frustum() && aux_view.show_frustum_fill())
        renderer.set_overlay(Overlay_slot::Frustum, frustum_overlay_mesh(view_proj, c_frustum_color), true,
                             aux_view.frustum_alpha());
      else
        renderer.set_overlay(Overlay_slot::Frustum, qt::Mesh{});

      if (aux_view.show_active_portals())
      {
        std::vector<uint8_t> drawn_leaf(leaf_ranges.size(), 0);
        if (visible_ptr)
        {
          for (const qt::Index_range& range : *visible_ptr)
          {
            for (size_t leaf = 0; leaf < leaf_ranges.size(); ++leaf)
            {
              if (!(leaf_ranges[leaf].first == range.first && leaf_ranges[leaf].count == range.count))
                continue;

              drawn_leaf[leaf] = 1;
              break;
            }
          }
        }
        else if (camera_leaf >= 0 && static_cast<size_t>(camera_leaf) < drawn_leaf.size())
          drawn_leaf[static_cast<size_t>(camera_leaf)] = 1;
        const std::array<qt::Plane, qt::c_frustum_plane_count>* split = (use_leaf_view && cull_portal_frustum) ? &frustum : nullptr;
        renderer.set_overlay(Overlay_slot::Active_portals,
                             active_portal_overlay_mesh(portal_set.portals, drawn_leaf, c_active_portal_color, c_face_lift_m,
                                                        split, c_active_miss_color),
                             true);
        renderer.set_overlay(Overlay_slot::Active_portal_edges,
                             active_portal_outline_mesh(portal_set.portals, drawn_leaf, c_active_edge_color, c_face_lift_m,
                                                        aux_view.camera().position, aux_view.portal_edge_px(), split,
                                                        c_active_miss_edge),
                             true);
      }
      else
      {
        renderer.set_overlay(Overlay_slot::Active_portals, qt::Mesh{});
        renderer.set_overlay(Overlay_slot::Active_portal_edges, qt::Mesh{});
      }
      std::vector<qt::Convex_polygon> hidden;
      if (use_leaf_view && aux_view.show_hidden_leaves())
      {
        hidden = hidden_leaf_polygons(leaf_tree, leaf_ranges, visible_ptr, aux_view.hidden_leaf_color());
        if (aux_view.show_hidden_leaf_outlines())
          renderer.set_overlay(Overlay_slot::Hidden_leaf_edges,
                               hidden_leaf_outline_mesh(hidden, aux_view.camera().position, aux_view.hidden_leaf_outline_px(),
                                                        aux_view.hidden_leaf_outline_color(), c_face_lift_m),
                               true);
        else
          renderer.set_overlay(Overlay_slot::Hidden_leaf_edges, qt::Mesh{});
      }
      else
        renderer.set_overlay(Overlay_slot::Hidden_leaf_edges, qt::Mesh{});
      renderer.set_overlay(Overlay_slot::Frustum_edges, camera_lines, true);
      if (use_leaf_view && aux_view.show_hidden_leaves())
        renderer.set_overlay(Overlay_slot::Hidden_leaves, qt::build_mesh(hidden), true, aux_view.hidden_leaf_alpha());
      else
        renderer.set_overlay(Overlay_slot::Hidden_leaves, qt::Mesh{});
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
        // Light from the main camera so the orbiting aux view is not a dark headlamp at distance.
        // Aux back-face cull is this pane's checkbox (default on): outside orbit of
        // inward-facing walls is a dollhouse. Always depth-test: BSP order is for the player.
        Draw_options aux_opts   = use_leaf_view ? leaf_opts : draw_opts;
        aux_opts.ambient        = std::max(aux_opts.ambient, 0.45f);
        aux_opts.back_face_cull = aux_view.back_face_cull();
        aux_opts.depth_test     = true;
        if (use_leaf_view)
          renderer.draw(aux_pass, aux_vp, camera.position, aux_opts, visible_ptr, Uniform_bank::Aux);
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

    if (renderer.scene_color_view() && renderer.depth_view())
    {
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
        // Leaves are convex and their faces point into empty space, so the depth buffer alone is correct. The PVS picks
        // which leaves to draw; an empty list (camera in solid) draws nothing and does not crash.
        renderer.draw(scene_pass, view_proj, camera.position, leaf_opts, visible_ptr);
      }
      else
        renderer.draw(scene_pass, view_proj, camera.position, draw_opts);
      // The highlight plane, the picked face and its outline, after the scene. Same uniform inputs as the draw above
      // (see Renderer::draw_overlays).
      renderer.draw_overlays(scene_pass, view_proj, camera.position, draw_opts);
      wgpuRenderPassEncoderEnd(scene_pass);
      wgpuRenderPassEncoderRelease(scene_pass);
      renderer.resolve_scene(encoder, swapchain.texture_view, view_proj, camera.position, ssao_opts);
      renderer.apply_bloom(encoder, swapchain.texture_view, renderer.depth_view(), view_proj, camera.position, draw_opts,
                           Uniform_bank::Scene, static_cast<uint32_t>(width), static_cast<uint32_t>(height));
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

#ifndef __EMSCRIPTEN__
  if (!viewer_prefs_path.empty())
  {
    qt::view::Viewer_prefs prefs;
    prefs.collide                 = collide;
    prefs.use_leaf_view           = use_leaf_view;
    prefs.color_by_leaf           = color_by_leaf;
    prefs.cull_portal_frustum     = cull_portal_frustum;
    prefs.show_clipped_portals    = show_clipped_portals;
    prefs.use_bsp_order           = use_bsp_order;
    prefs.back_face_cull          = draw_opts.back_face_cull;
    prefs.edges                   = draw_opts.edges;
    prefs.lighting                = draw_opts.lighting;
    prefs.depth_test              = draw_opts.depth_test;
    prefs.grid                    = draw_opts.grid;
    prefs.ssao                    = ssao;
    prefs.ssao_radius_m           = ssao_radius_m;
    prefs.ssao_bias_m             = ssao_bias_m;
    prefs.ssao_strength           = ssao_strength;
    prefs.tree_open               = tree_view.open;
    prefs.aux_open                = aux_view.open();
    prefs.aux_show_frustum        = aux_view.show_frustum();
    prefs.aux_show_frustum_wireframe = aux_view.show_frustum_wireframe();
    prefs.aux_show_frustum_fill      = aux_view.show_frustum_fill();
    prefs.aux_frustum_alpha         = aux_view.frustum_alpha();
    prefs.aux_follow_player  = aux_view.follow_player();
    prefs.aux_back_face_cull = aux_view.back_face_cull();
    prefs.aux_show_active_portals = aux_view.show_active_portals();
    prefs.aux_portal_edge_px      = aux_view.portal_edge_px();
    prefs.aux_show_hidden_leaves  = aux_view.show_hidden_leaves();
    prefs.aux_hidden_leaf_alpha           = aux_view.hidden_leaf_alpha();
    prefs.aux_hidden_leaf_color           = aux_view.hidden_leaf_color();
    prefs.aux_show_hidden_leaf_outlines   = aux_view.show_hidden_leaf_outlines();
    prefs.aux_hidden_leaf_outline_color   = aux_view.hidden_leaf_outline_color();
    prefs.aux_hidden_leaf_outline_px      = aux_view.hidden_leaf_outline_px();
    prefs.annotate_solid_faces    = tree_view.annotate_solid_faces;
    prefs.annotate_solid_cell     = tree_view.annotate_solid_cell;
    prefs.light_radius_m          = draw_opts.light_radius_m;
    prefs.light_intensity         = draw_opts.light_intensity;
    prefs.ambient                 = draw_opts.ambient;
    prefs.grid_spacing_m          = draw_opts.grid_spacing_m;
    prefs.move_speed_mps          = camera.move_speed_mps;
    prefs.clear_r                 = clear_color.x;
    prefs.clear_g                 = clear_color.y;
    prefs.clear_b                 = clear_color.z;
    prefs.colors_open             = colors_open;
    prefs.color_plane             = c_plane_color;
    prefs.color_face              = c_face_color;
    prefs.color_outline           = c_outline_color;
    prefs.color_solid_cell        = c_solid_cell_color;
    prefs.color_player_aabb       = c_player_aabb_color;
    prefs.color_frustum           = c_frustum_color;
    prefs.color_camera_line       = c_camera_line_color;
    prefs.color_active_portal     = c_active_portal_color;
    prefs.color_portal            = c_portal_color;
    prefs.color_portal_tree       = c_portal_tree_color;
    prefs.color_portal_look       = c_portal_look_color;
    prefs.color_portal_initial    = c_portal_initial_color;
    prefs.color_portal_hover      = c_portal_hover_color;
    prefs.color_portal_outline     = c_portal_outline_color;
    prefs.portal_outline_thickness = c_portal_outline_thickness;
    prefs.portal_outline_unit      = c_portal_outline_unit;
    prefs.color_active_edge       = c_active_edge_color;
    prefs.color_active_miss       = c_active_miss_color;
    prefs.color_active_miss_edge  = c_active_miss_edge;
    prefs.bloom_enabled   = qt::view::c_bloom_enabled;
    prefs.bloom_intensity = qt::view::c_bloom_intensity;
    prefs.bloom_radius_px = qt::view::c_bloom_radius_px;
    qt::view::save_viewer_prefs(viewer_prefs_path, prefs);
  }
#endif

  aux_view.shutdown();
  renderer.shutdown();
  qt::hal::viewer_shutdown();
  return 0;
}
