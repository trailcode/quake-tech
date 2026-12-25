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
#include <platform/wgpu_app.h>
#include <view/viewer_glue.h>
#include <view/leaf_skeleton.h>

#include <ui/bsp_tree.h>
#include <view/view_aux.h>
#include <world/io.h>
#include "world_validate.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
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

#if defined(IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
#include <webgpu/webgpu_cpp.h>
#endif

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



// Highlight colors, and how far overlays sit off coplanar geometry so they do not fight it for depth.
const glm::vec3 c_def_plane_color          = glm::vec3(1.0f, 0.9f, 0.1f);
const glm::vec3 c_def_face_color           = glm::vec3(1.0f, 0.35f, 0.85f);
const glm::vec3 c_def_outline_color        = glm::vec3(1.0f, 1.0f, 1.0f);
const glm::vec3 c_def_solid_cell_color     = glm::vec3(0.95f, 0.22f, 0.18f);
const glm::vec3 c_def_player_aabb_color    = glm::vec3(0.25f, 0.95f, 0.45f);
constexpr float c_def_frustum_alpha        = 0.18f;
const glm::vec3 c_def_frustum_color        = glm::vec3(0.22f, 0.55f, 1.00f);
const glm::vec3 c_def_camera_line_color    = glm::vec3(0.0f, 1.0f, 0.0f);
const glm::vec3 c_def_active_portal_color  = glm::vec3(0.20f, 0.40f, 1.00f);
const glm::vec3 c_def_portal_color         = glm::vec3(0.2f, 0.85f, 1.0f);
const glm::vec3 c_def_portal_tree_color    = glm::vec3(1.0f, 0.9f, 0.1f);
const glm::vec3 c_def_portal_look_color    = glm::vec3(1.0f, 0.35f, 0.85f);
const glm::vec3 c_def_portal_initial_color = glm::vec3(0.55f, 0.25f, 0.85f);
const glm::vec3 c_def_portal_outline_color = glm::vec3(1.0f, 1.0f, 1.0f);
const glm::vec3 c_def_active_edge_color    = glm::vec3(1.0f, 1.0f, 1.0f);
const glm::vec3 c_def_active_miss_color    = glm::vec3(1.00f, 0.55f, 0.15f);
const glm::vec3 c_def_active_miss_edge     = glm::vec3(1.00f, 0.70f, 0.20f);

glm::vec3       c_plane_color          = c_def_plane_color;
glm::vec3       c_face_color           = c_def_face_color;
glm::vec3       c_outline_color        = c_def_outline_color;
glm::vec3       c_solid_cell_color     = c_def_solid_cell_color;
glm::vec3       c_player_aabb_color    = c_def_player_aabb_color;
glm::vec3       c_frustum_color        = c_def_frustum_color;
glm::vec3       c_camera_line_color    = c_def_camera_line_color;
glm::vec3       c_active_portal_color  = c_def_active_portal_color;
glm::vec3       c_portal_color         = c_def_portal_color;
glm::vec3       c_portal_tree_color    = c_def_portal_tree_color;
glm::vec3       c_portal_look_color    = c_def_portal_look_color;
glm::vec3       c_portal_initial_color = c_def_portal_initial_color;
glm::vec3       c_portal_outline_color = c_def_portal_outline_color;
glm::vec3       c_active_edge_color    = c_def_active_edge_color;
glm::vec3       c_active_miss_color    = c_def_active_miss_color;
glm::vec3       c_active_miss_edge     = c_def_active_miss_edge;
constexpr float c_face_lift_m          = 0.01f;
constexpr float c_portal_outline_m     = 0.04f; // edge band width so small openings read clearly
#ifndef __EMSCRIPTEN__
#endif


#ifndef __EMSCRIPTEN__
#endif
} // namespace

int main(int argc, char** argv)
{
  if (!platform::viewer_startup(argc, argv, "quake-tech"))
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

  View_aux    aux_view;
  std::string aux_error;
  if (!aux_view.init(platform::viewer_platform().device, platform::viewer_platform().surface_config.format, aux_error))
  {
    std::fprintf(stderr, "Aux view init failed: %s\n", aux_error.c_str());
    return 1;
  }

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
  std::vector<Convex_polygon> world = generated.polygons;
  Bsp_options                 bsp_options;
  Bsp_tree                    tree;
  bool                        node_tree_ready = false;
  Bsp_leaf_options            leaf_options;
  leaf_options.balance_weight           = bsp_options.balance_weight;
  Bsp_leaf_tree               leaf_tree = compile_bsp_leaf(world, leaf_options);
  std::vector<Convex_polygon> shown     = world;
  Mesh                        mesh      = build_mesh(shown);
  glm::vec3                   world_min;
  glm::vec3                   world_max;
  polygon_bounds(world, world_min, world_max); // the hover highlight's plane is clipped to this box

  // The leaf mesh: the leaf tree's polygons, grouped per leaf, so each leaf is one range of indices. Rebuilt only when
  // the tree or the colors change (see rebuild_leaf_mesh). Drawing uses the lesson-10 clipped PVS.
  bool                     color_by_leaf   = true;
  bool                     leaf_mesh_dirty = true;
  Mesh                     leaf_mesh;
  std::vector<Index_range> leaf_ranges;             // one range per leaf; the PVS selects a subset each frame
  bool                     lock_render_set = false; // freeze the PVS draw set; collision stays off while locked
  int32_t                  locked_leaf     = -1;
  std::vector<Index_range> locked_visible;
  Pvs_set                  pvs;
  Pvs_calc_stats           pvs_stats;
  size_t                   pvs_rle_bytes        = 0;
  size_t                   pvs_visible_pairs    = 0;
  bool                     pvs_cancel_requested = false;
  std::function<void(const char*, float)> gen_progress;
  bool                     gen_pending          = true;
  Portal_set               portal_set;
  Pvs_portals              pvs_portals;
  int32_t                  debug_one_way_portal = -1; // index into pvs_portals.portals; -1: none
  bool                     draw_portal_possible = false;
  std::vector<Portal>      initial_portals;
  bool                     show_clipped_portals  = true;
  bool                     show_initial_portals  = false;
  int32_t                  shown_portal_tree     = -1; // leaf-tree node whose portals are accented (-1: none)
  int32_t                  shown_portal_look     = -1; // portal under the FPV crosshair (-1: none)
  auto                     upload_portal_overlay = [&](int32_t tree_portal_node, int32_t look_portal)
  {
    shown_portal_tree = tree_portal_node;
    shown_portal_look = look_portal;
    if (!show_clipped_portals && !show_initial_portals)
    {
      renderer.set_overlay(Overlay_slot::Portals, Mesh{});
      return;
    }

    Mesh mesh;
    if (show_clipped_portals)
    {
      // Fill plus a white edge band so the small openings read against the walls.
      for (size_t i = 0; i < portal_set.portals.size(); ++i)
      {
        const Portal&  portal = portal_set.portals[i];
        Convex_polygon poly   = portal.polygon;
        if (static_cast<int32_t>(i) == look_portal)
          poly.color = c_portal_look_color;
        else if (tree_portal_node >= 0 && portal.node == tree_portal_node)
          poly.color = c_portal_tree_color;
        else
          poly.color = c_portal_color;
        const std::vector<Convex_polygon> lifted = overlay_lifted_polygons(poly, portal.plane.normal, c_face_lift_m);
        view::append_mesh(mesh, build_mesh(lifted));
        view::append_mesh(mesh, face_outline_mesh(poly, c_portal_outline_m, c_face_lift_m, c_portal_outline_color));
      }
    }

    if (show_initial_portals)
    {
      std::vector<Convex_polygon> polys;
      polys.reserve(initial_portals.size() * 2);
      for (const Portal& portal : initial_portals)
      {
        Convex_polygon poly                      = portal.polygon;
        poly.color                               = c_portal_initial_color;
        const std::vector<Convex_polygon> lifted = overlay_lifted_polygons(poly, portal.plane.normal, c_face_lift_m);
        polys.insert(polys.end(), lifted.begin(), lifted.end());
      }
      view::append_mesh(mesh, build_mesh(polys));
    }
    renderer.set_overlay(Overlay_slot::Portals, mesh);
  };

  World_check world_check;
  std::string world_io_status;
  char        world_path[512] = "/worlds/test_world.pvsb";
#ifndef __EMSCRIPTEN__
  {
    const std::filesystem::path dir = platform::viewer_exe_directory(argc, argv);
    const std::string           p   = dir.empty() ? std::string("test_world.pvsb") : (dir / "test_world.pvsb").string();
    std::snprintf(world_path, sizeof(world_path), "%s", p.c_str());
  }
#endif

  auto rebuild_leaf_mesh = [&](bool calculate = true)
  {
    leaf_mesh       = build_mesh(leaf_polygons(leaf_tree, color_by_leaf));
    leaf_ranges     = leaf_index_ranges(leaf_tree);
    initial_portals = build_initial_portals(leaf_tree, world_min, world_max);
    portal_set      = build_portals(leaf_tree, world_min, world_max);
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
        if (pvs_sees(pvs, a, b))
          ++pvs_visible_pairs;
      }
    }
    for (size_t i = 0; i < leaf_tree.leaves.size(); ++i)
      leaf_tree.leaves[i].pvs_row = static_cast<uint32_t>(i);
    if (debug_one_way_portal >= static_cast<int32_t>(pvs_portals.portals.size()))
      debug_one_way_portal = -1;
    upload_portal_overlay(-1, -1);
    leaf_mesh_dirty = true;
    // Index ranges belong to the old mesh; drop any locked render set.
    lock_render_set = false;
    locked_leaf     = -1;
    locked_visible.clear();
    world_check = validate_compiled_world(leaf_tree, world_min, world_max);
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
  int32_t               shown_highlight       = -1;
  int32_t               shown_plane           = -1; // node whose plane the overlay holds (-1: none)
  int32_t               shown_face            = -1; // polygon / tree-face key whose fill the overlays hold (-1: none)
  int32_t               shown_face_steps      = 0;  // that outline's width, in 2 mm steps
  int32_t               shown_solid_cell_term = -1; // solid S terminator whose cell is in the Face overlay (-1: none)
  glm::vec3             shown_player_aabb     = glm::vec3(1.0e9f); // last camera.position baked into Face overlay
  Bsp_layout            layout;
  Bsp_tree              leaf_skeleton         = view::leaf_skeleton_from_leaf_tree(leaf_tree);
  Bsp_layout            leaf_layout           = compute_bsp_layout(leaf_skeleton);
  bool                  sort_leaves_painter   = false; // optional: leaf ranges in tree back-to-front order
  Leaf_cull_stats       cull_stats;
  Bsp_tree_view_state     tree_view;
  Bsp_tree_highlight_kind highlight_kind = Bsp_tree_highlight_kind::Portal;
  // Leaf skeleton until the user asks for Node geom; otherwise an open tree window compiles the oracle on Generate.
  Mesh                  overlay_face_scene; // Face slot without the player AABB (AABB is Aux only)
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

    tree            = compile_bsp_node(world, bsp_options);
    layout          = compute_bsp_layout(tree);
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
    shown       = world;
    polygon_bounds(world, world_min, world_max);
    invalidate_node_tree();
    leaf_options.balance_weight = bsp_options.balance_weight;
    report("Compiling leaf tree...", 0.45f);
    const auto t_leaf           = clock::now();
    leaf_tree                   = compile_bsp_leaf(world, leaf_options);
    csg_timings.leaf_ms         = std::chrono::duration<float, std::milli>(clock::now() - t_leaf).count();
    csg_timings.leaf_count      = leaf_tree.leaves.size();
    leaf_skeleton               = view::leaf_skeleton_from_leaf_tree(leaf_tree);
    leaf_layout                 = compute_bsp_layout(leaf_skeleton);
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
    aux_view.reset_camera(world_min, world_max);
  };

  auto apply_loaded_world = [&](Compiled_world loaded, const std::string& src_path)
  {
    leaf_tree = std::move(loaded.tree);
    pvs       = std::move(loaded.pvs);
    polygon_bounds(leaf_tree.polygons, world_min, world_max);
    world                 = leaf_tree.polygons;
    invalidate_node_tree();
    leaf_skeleton         = view::leaf_skeleton_from_leaf_tree(leaf_tree);
    leaf_layout           = compute_bsp_layout(leaf_skeleton);
    tree_view.pinned_node = -1;
    shown_plane           = -1;
    shown_face            = -2;
    mesh_dirty            = true;
    rebuild_leaf_mesh(false);
    world_io_status = "Loaded " + src_path;
  };

  auto save_compiled_world = [&]()
  {
    Compiled_world cw;
    cw.tree = leaf_tree;
    cw.pvs  = pvs;
    std::string err;
    if (!save_world_file(world_path, cw, err))
      world_io_status = err;
    else
      world_io_status = std::string("Saved ") + world_path;
  };

  auto load_compiled_world = [&]()
  {
    Compiled_world loaded;
    std::string    err;
    if (!load_world_file(world_path, loaded, err))
      world_io_status = err;
    else
      apply_loaded_world(std::move(loaded), world_path);
  };

  Bsp_tree_highlight_kind shown_highlight_kind = highlight_kind;
  glm::vec3               los_target           = generated.look_target;

  // The surface and the scene/depth targets must always be resized together.
  auto resize_all = [&](int width, int height)
  {
    platform::viewer_resize_surface(width, height);
    std::string err;
    if (!renderer.resize_depth(static_cast<uint32_t>(width), static_cast<uint32_t>(height), err))
      std::fprintf(stderr, "Depth resize failed: %s\n", err.c_str());
  };

  auto present_progress = [&](const char* stage, float frac)
  {
    glfwPollEvents();
#ifdef __EMSCRIPTEN__
    emscripten_sleep(0);
#endif
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0)
      return;

    if (width != platform::viewer_platform().surface_width || height != platform::viewer_platform().surface_height)
      resize_all(width, height);

    WGPUSurfaceTexture surface_texture;
    wgpuSurfaceGetCurrentTexture(platform::viewer_platform().surface, &surface_texture);
    if (ImGui_ImplWGPU_IsSurfaceStatusError(surface_texture.status))
      return;

    if (ImGui_ImplWGPU_IsSurfaceStatusSubOptimal(surface_texture.status))
    {
      if (surface_texture.texture)
        wgpuTextureRelease(surface_texture.texture);
      return;
    }

    WGPUTextureView texture_view = wgpuTextureCreateView(surface_texture.texture, nullptr);
    ImGui_ImplWGPU_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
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
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(platform::viewer_platform().device, &enc_desc);
    WGPURenderPassColorAttachment ui_color = {};
    ui_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    ui_color.loadOp                        = WGPULoadOp_Clear;
    ui_color.storeOp                       = WGPUStoreOp_Store;
    ui_color.clearValue                    = {0.08f, 0.09f, 0.11f, 1.0f};
    ui_color.view                          = texture_view;
    WGPURenderPassDescriptor ui_desc       = {};
    ui_desc.colorAttachmentCount           = 1;
    ui_desc.colorAttachments               = &ui_color;
    WGPURenderPassEncoder pass             = wgpuCommandEncoderBeginRenderPass(encoder, &ui_desc);
    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBufferDescriptor cmd_desc = {};
    WGPUCommandBuffer           cmd      = wgpuCommandEncoderFinish(encoder, &cmd_desc);
    wgpuQueueSubmit(platform::viewer_platform().queue, 1, &cmd);
#ifndef __EMSCRIPTEN__
    wgpuSurfacePresent(platform::viewer_platform().surface);
#endif
    wgpuTextureViewRelease(texture_view);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);
    wgpuCommandBufferRelease(cmd);
    if (surface_texture.texture)
      wgpuTextureRelease(surface_texture.texture);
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

  Camera camera;
  camera.position = generated.spawn; // first room, looking toward the last room
  camera.look_at(generated.look_target);
  aux_view.reset_camera(world_min, world_max);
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
  glm::vec3 orbit_pivot     = 0.5f * (world_min + world_max);
  bool      orbit_lmb_down  = false;
  bool      orbit_rmb_down  = false;
  bool      orbit_lmb_moved = false;
  ImVec2    orbit_last_mouse{0.0f, 0.0f};

  auto depth_pick_point_ = [&](const glm::mat4& view_proj, float mouse_x, float mouse_y, glm::vec3& out) -> bool
  {
    if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f)
      return false;

    const float        ndc_x = 2.0f * mouse_x / io.DisplaySize.x - 1.0f;
    const float        ndc_y = 1.0f - 2.0f * mouse_y / io.DisplaySize.y;
    const Bsp_pick_ray ray = bsp_screen_ray(view_proj, ndc_x, ndc_y);
    Bsp_pick           pick;
    if (node_tree_ready)
      pick = bsp_pick_polygon(tree, ray);

    if (pick.polygon < 0)
    {
      // Sky or a gap: keep the pivot under the cursor, at the distance of the old pivot.
      out = ray.origin + ray.direction * std::max(1.0f, glm::length(orbit_pivot - ray.origin));
      return true;
    }

    out = ray.origin + ray.direction * pick.distance_m;
    return true;
  };

#ifndef __EMSCRIPTEN__
  const std::filesystem::path exe_dir = platform::viewer_exe_directory(argc, argv);
  const std::filesystem::path viewer_prefs_path = exe_dir.empty() ? std::filesystem::path{} : (exe_dir / "viewer.ini");
  {
    view::Viewer_prefs prefs;
    if (!viewer_prefs_path.empty() && view::load_viewer_prefs(viewer_prefs_path, prefs))
    {
      collide                        = prefs.collide;
      use_leaf_view                  = prefs.use_leaf_view;
      color_by_leaf                  = prefs.color_by_leaf;
      cull_portal_frustum            = prefs.cull_portal_frustum;
      show_clipped_portals           = prefs.show_clipped_portals;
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
      c_camera_line_color            = prefs.color_camera_line;
      c_active_portal_color          = prefs.color_active_portal;
      c_portal_color                 = prefs.color_portal;
      c_portal_tree_color            = prefs.color_portal_tree;
      c_portal_look_color            = prefs.color_portal_look;
      c_portal_initial_color         = prefs.color_portal_initial;
      c_portal_outline_color         = prefs.color_portal_outline;
      c_active_edge_color            = prefs.color_active_edge;
      c_active_miss_color            = prefs.color_active_miss;
      c_active_miss_edge             = prefs.color_active_miss_edge;
      rebuild_leaf_mesh();
      upload_portal_overlay(-1, -1);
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
      camera.position = generated.spawn;
      camera.look_at(generated.look_target);
      los_target      = generated.look_target;
      orbit_pivot     = 0.5f * (world_min + world_max);
      gen_pending     = false;
    }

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

    if (!mouse_captured && !io.WantCaptureMouse && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
    {
      glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
      glfwGetCursorPos(window, &last_cursor_x, &last_cursor_y);
      mouse_captured  = true;
      orbit_lmb_down  = false;
      orbit_rmb_down  = false;
      orbit_lmb_moved = false;
    }

    const float     aspect_input    = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const glm::mat4 view_proj_input = camera.projection(aspect_input) * camera.view();

    Camera_input cam_input;
    auto         key_down = [&](int key)
    {
      return glfwGetKey(window, key) == GLFW_PRESS;
    };

    if (mouse_captured)
    {
      // WASD and mouse look while captured. Keep looking even if the cursor clips an ImGui pane:
      // GLFW_CURSOR_DISABLED still reports motion, and pausing on WantCaptureMouse froze FPV.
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
    else if (!io.WantCaptureMouse)
    {
      // Google Earth style: left-drag orbits, right-drag pans, wheel / W / S zoom toward the orbit pivot.
      if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
      {
        orbit_lmb_down   = true;
        orbit_lmb_moved  = false;
        orbit_last_mouse = io.MousePos;
        glm::vec3 hit;
        if (depth_pick_point_(view_proj_input, io.MousePos.x, io.MousePos.y, hit))
          orbit_pivot = hit;
      }

      if (orbit_lmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Left))
      {
        const float dx = io.MousePos.x - orbit_last_mouse.x;
        const float dy = io.MousePos.y - orbit_last_mouse.y;
        if (dx * dx + dy * dy > 4.0f)
          orbit_lmb_moved = true;

        if (orbit_lmb_moved)
          camera.orbit_around(orbit_pivot, dx, dy);
        orbit_last_mouse = io.MousePos;
      }

      if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        orbit_lmb_down = false;

      if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
      {
        orbit_rmb_down   = true;
        orbit_last_mouse = io.MousePos;
      }

      if (orbit_rmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Right))
      {
        const float dx   = io.MousePos.x - orbit_last_mouse.x;
        const float dy   = io.MousePos.y - orbit_last_mouse.y;
        const float dist = std::max(Camera::c_orbit_min_distance_m, glm::length(camera.position - orbit_pivot));
        camera.pan_along_view(orbit_pivot, dx, dy, 0.0015f * dist);
        orbit_last_mouse = io.MousePos;
      }

      if (ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        orbit_rmb_down = false;

      if (io.MouseWheel != 0.0f)
        camera.zoom_toward(orbit_pivot, std::exp(-io.MouseWheel * 0.15f));
    }
    if (!io.WantTextInput)
    {
      // Doom / Quake arrows any time. In free mouse mode W/S zoom instead of flying.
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

      if (!mouse_captured)
      {
        const float zoom_dir = (key_down(GLFW_KEY_W) ? 1.0f : 0.0f) - (key_down(GLFW_KEY_S) ? 1.0f : 0.0f);
        if (zoom_dir != 0.0f)
          camera.zoom_toward(orbit_pivot, std::exp(-zoom_dir * 1.5f * io.DeltaTime));
      }

      cam_input.move_forward = glm::clamp(cam_input.move_forward, -1.0f, 1.0f);
      cam_input.move_right   = glm::clamp(cam_input.move_right, -1.0f, 1.0f);
    }
    // L toggles a frozen PVS render set (and forces collision off while locked).
    const bool l_down = key_down(GLFW_KEY_L);
    if (l_down && !l_was_down && !io.WantTextInput)
    {
      lock_render_set = !lock_render_set;
      if (lock_render_set)
      {
        locked_leaf    = bsp_find_leaf(leaf_tree, camera.position);
        locked_visible = leaf_ranges_visible(leaf_ranges, pvs, locked_leaf);
      }
      else
      {
        locked_leaf = -1;
        locked_visible.clear();
      }
    }
    l_was_down = l_down;

    const glm::vec3 position_before = camera.position;
    camera.update(io.DeltaTime, cam_input);
    // Collision only in FPV: Earth orbit sits on a sphere and should not slide off the pivot.
    if (mouse_captured && collide && !lock_render_set)
      camera.position = view::slide_move_solid(leaf_tree, position_before, camera.position, view::Player_body::camera_radius_m);

    if (ImGui::BeginMainMenuBar())
    {
      if (ImGui::BeginMenu("File"))
      {
        if (ImGui::MenuItem("Save world"))
          save_compiled_world();

        if (ImGui::MenuItem("Load world"))
          load_compiled_world();
        ImGui::EndMenu();
      }

      if (ImGui::BeginMenu("View"))
      {
        ImGui::MenuItem("BSP tree", nullptr, &tree_view.open);
        ImGui::MenuItem("Aux view", nullptr, &aux_view.open());
        ImGui::MenuItem("Annotation colors", nullptr, &colors_open);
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
            orbit_lmb_down  = false;
            orbit_rmb_down  = false;
            orbit_lmb_moved = false;
          }
          else
          {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            mouse_captured = false;
          }
        }
      }
      ImGui::SliderFloat("Fly speed (m/s)", &camera.move_speed_mps, 0.5f, 75.0f);
      ImGui::BeginDisabled(lock_render_set);
      ImGui::Checkbox("Collide with walls", &collide);
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Detect walls with the leaf tree and slide along them instead of passing through.\n"
                          "Only in FPV (Camera mode). Off while the render set is locked (L).");

      if (lock_render_set)
        ImGui::TextDisabled("  Collision: off (render set locked, press L)");
      else if (!collide)
        ImGui::TextDisabled("  Collision: off");
      else if (!mouse_captured)
        ImGui::TextDisabled("  Collision: on, but only FPV collides (Camera mode -> FPV)");
      else
        ImGui::TextDisabled("  Collision: active (FPV)");
      ImGui::SliderFloat("Field of view (deg)", &camera.fov_y_deg, 30.0f, 110.0f);
      ImGui::SliderFloat("Look sensitivity", &camera.look_sensitivity, 0.0005f, 0.01f, "%.4f", ImGuiSliderFlags_Logarithmic);
      ImGui::Text("Orbit pivot: x %.2f  y %.2f  z %.2f m", orbit_pivot.x, orbit_pivot.y, orbit_pivot.z);
      ImGui::Separator();
      ImGui::TextDisabled("%s", mouse_captured
                                    ? "FPV: WASD move, Shift fast, mouse look, Esc or Camera mode -> Earth"
                                    : "Earth: LMB orbit, RMB pan, wheel/W/S zoom; double-click or Camera mode -> FPV");
      ImGui::TextDisabled("Aux view (View menu): same draw set as the main camera; Earth orbit only.");
      ImGui::TextDisabled("Arrows: Up/Down move, Left/Right turn (Alt strafes)");
      ImGui::TextDisabled("PgUp/PgDn look up/down, End levels the view");
      ImGui::TextDisabled("L locks the current PVS render set (collision off until unlocked)");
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
      ImGui::Checkbox("SSAO", &ssao);
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Screen-space ambient occlusion from the depth buffer. Darkens contacts and corners.");

      if (ssao)
      {
        ImGui::SliderFloat("SSAO radius (m)", &ssao_radius_m, 0.10f, 2.50f);
        ImGui::SliderFloat("SSAO bias (m)", &ssao_bias_m, 0.005f, 0.120f);
        ImGui::SliderFloat("SSAO strength", &ssao_strength, 0.0f, 1.0f);
      }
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
      ImGui::Text("Polygons: %zu  Triangles: %zu", shown.size(), mesh.triangle_indices.size() / 3);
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
      tree                        = compile_bsp_node(world, bsp_options);
      layout                      = compute_bsp_layout(tree);
      node_tree_ready             = true;
      tree_view.pinned_node       = -1; // node numbers belong to the old tree
      shown_plane                 = -1; // so the overlays are rebuilt from the new tree
      shown_face                  = -2;
      mesh_dirty                  = true;
      leaf_options.balance_weight = bsp_options.balance_weight;
      leaf_tree                   = compile_bsp_leaf(world, leaf_options);
      leaf_skeleton               = view::leaf_skeleton_from_leaf_tree(leaf_tree);
      leaf_layout                 = compute_bsp_layout(leaf_skeleton);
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
      ImGui::Text("Camera is in %s space (node tree)", classify_point_solid(tree, camera.position) ? "SOLID" : "empty");
      ImGui::DragFloat3("Line-of-sight target (m)", &los_target.x, 0.05f);
      ImGui::Text("Line of sight to target: node tree %s",
                  line_of_sight_clear(tree, camera.position, los_target) ? "clear" : "BLOCKED");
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
      upload_portal_overlay(shown_portal_tree, shown_portal_look);

    ImGui::SameLine();
    if (ImGui::Checkbox("Show initial portals", &show_initial_portals))
      upload_portal_overlay(shown_portal_tree, shown_portal_look);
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
          if (pvs_get_bit(pv.possible, leaf))
            poss.push_back(static_cast<uint32_t>(leaf));
        }
        ImGui::Text("Possible leaves (%zu):", poss.size());
        for (uint32_t leaf : poss)
          ImGui::Text("  %u%s", leaf, pvs_get_bit(pv.actual, leaf) ? " (actual)" : "");
      }
    }
    const int32_t camera_leaf = bsp_find_leaf(leaf_tree, camera.position);
    if (camera_leaf >= 0)
      ImGui::Text("Camera leaf: %d (empty space)", camera_leaf);
    else
      ImGui::Text("Camera leaf: none (SOLID space; nothing is drawn)");
    {
      std::vector<uint32_t> visible;
      if (lock_render_set)
      {
        if (locked_leaf >= 0)
          pvs_visible_leaves(pvs, static_cast<uint32_t>(locked_leaf), visible);
        ImGui::Text("PVS locked: %zu of %zu leaves (from leaf %d)", visible.size(), leaf_tree.leaves.size(), locked_leaf);
      }
      else
      {
        if (camera_leaf >= 0)
          pvs_visible_leaves(pvs, static_cast<uint32_t>(camera_leaf), visible);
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
        const Portal& p     = portal_set.portals[pi];
        const int32_t other = (p.leaf_a == camera_leaf) ? p.leaf_b : p.leaf_a;
        ImGui::Text("  portal %u -> leaf %d", pi, other);
      }
    }
    ImGui::Text("Line of sight to target: leaf tree %s",
                line_of_sight_clear(leaf_tree, camera.position, los_target) ? "clear" : "BLOCKED");
    {
      const bool was_locked = lock_render_set;
      if (ImGui::Checkbox("Lock render set (L)", &lock_render_set))
      {
        if (lock_render_set && !was_locked)
        {
          locked_leaf    = bsp_find_leaf(leaf_tree, camera.position);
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
          ImGui::SetTooltip("Opaque edge bands of the clip volume.");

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
        changed |= ImGui::ColorEdit3("Portal (tree)", &c_portal_tree_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Portal (look)", &c_portal_look_color.x, ImGuiColorEditFlags_NoAlpha);
        changed |= ImGui::ColorEdit3("Initial portals", &c_portal_initial_color.x, ImGuiColorEditFlags_NoAlpha);
        ImGui::SeparatorText("Portal screen door");
        Door_options& door = renderer.door_options();
        ImGui::SliderFloat("Portal opacity", &door.portal_alpha, 0.0f, 1.0f);
        ImGui::SliderFloat("Active portal opacity", &door.active_alpha, 0.0f, 1.0f);
        ImGui::SliderInt("Door cell (px)", &door.cell_px, 1, 8);
        ImGui::Combo("Door pattern", &door.pattern, "Bayer 4x4\0Checker\0Bars\0");
        if (ImGui::Button("Reset door"))
          door = Door_options{};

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
          c_portal_outline_color = c_def_portal_outline_color;
          c_active_edge_color    = c_def_active_edge_color;
          c_active_miss_color    = c_def_active_miss_color;
          c_active_miss_edge     = c_def_active_miss_edge;
          changed                = true;
        }

        if (changed)
        {
          shown_plane       = -1;
          shown_face        = -2;
          shown_player_aabb = glm::vec3(1.0e9f);
          upload_portal_overlay(shown_portal_tree, shown_portal_look);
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
    const Bsp_tree&            ui_tree   = portal_hl ? leaf_skeleton : tree;
    const Bsp_layout&          ui_layout = portal_hl ? leaf_layout : layout;
    std::vector<Bsp_path_step> camera_path;
    const int32_t              camera_terminator = bsp_find_path(ui_tree, camera.position, camera_path);
    std::vector<uint8_t>       in_view;
    bsp_nodes_in_view(ui_tree, view_proj, camera.position, in_view);

    Bsp_tree_view_frame tree_frame;
    tree_frame.tree              = &ui_tree;
    tree_frame.layout            = &ui_layout;
    tree_frame.camera_path       = &camera_path;
    tree_frame.camera_terminator = camera_terminator;
    tree_frame.in_view           = &in_view;
    tree_frame.eye               = camera.position;

    // Picking: with the mouse free (not in fly mode) and not over any ImGui window, the face under the cursor names
    // the node that owns it, and the tree window marks that node. Over a window ImGui wants the mouse, so this never
    // competes with hovering a node in the tree. Face pick uses the node oracle when it is built.
    Bsp_pick pick;
    if (node_tree_ready && !mouse_captured && !io.WantCaptureMouse && ImGui::IsMousePosValid() && io.DisplaySize.x > 0.0f &&
        io.DisplaySize.y > 0.0f)
    {
      const float ndc_x = 2.0f * io.MousePos.x / io.DisplaySize.x - 1.0f;
      const float ndc_y = 1.0f - 2.0f * io.MousePos.y / io.DisplaySize.y;
      pick              = bsp_pick_polygon(tree, bsp_screen_ray(view_proj, ndc_x, ndc_y));
      if (!portal_hl)
        tree_frame.picked_node = pick.node;
    }
    const char*           hover_help =
        (highlight_kind == Bsp_tree_highlight_kind::Portal) ? c_bsp_tree_help_portal : c_bsp_tree_help_node;
    Bsp_tree_highlight_ui highlight_ui;
    highlight_ui.kind            = &highlight_kind;
    highlight_ui.pinned_node     = &tree_view.pinned_node;
    highlight_ui.hover_help      = &hover_help;
    tree_frame.after_legend      = draw_bsp_tree_highlight_radios_;
    tree_frame.after_legend_user = &highlight_ui;
    tree_frame.hover_help        = &hover_help;
    const int32_t highlight = draw_bsp_tree_window(tree_view, tree_frame);

    // Switching highlight kind clears the other mode's 3D cues so plane and portal accents cannot fight.
    if (highlight_kind != shown_highlight_kind)
    {
      shown_highlight_kind = highlight_kind;
      shown_plane          = -1;
      shown_highlight      = -2; // force a node-mesh rebuild without the old tint
      mesh_dirty           = true;
      if (portal_hl)
        renderer.set_overlay(Overlay_slot::Plane, Mesh{});
    }

    // Solid S hover: optional parent-face and solid-cell annotations (BSP tree window checkboxes).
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
            plane_overlay_mesh(tree.planes[static_cast<size_t>(tree.nodes[static_cast<size_t>(plane_node)].plane)], world_min,
                               world_max, c_plane_color, c_face_lift_m),
            false);
      else
        renderer.set_overlay(Overlay_slot::Plane, Mesh{});
    }

    // FPV: the portal under the crosshair (screen center). Free mouse keeps look accent cleared.
    int32_t look_portal = -1;
    if (mouse_captured && show_clipped_portals && !portal_set.portals.empty())
    {
      const Bsp_pick_ray ray = bsp_screen_ray(view_proj, 0.0f, 0.0f);
      look_portal            = pick_portal(portal_set.portals, ray.origin, ray.direction, nullptr);
    }
    // Tree "Portal" mode accents every portal that started on the hovered leaf-tree node (Portal::node).
    const int32_t tree_portal_node = (portal_hl && highlight >= 0) ? highlight : -1;
    if (tree_portal_node != shown_portal_tree || look_portal != shown_portal_look)
      upload_portal_overlay(tree_portal_node, look_portal);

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
      Mesh faces;
      Mesh outlines;
      if (tree_faces)
      {
        const Bsp_node& node  = tree.nodes[static_cast<size_t>(highlight)];
        const float     width = static_cast<float>(face_steps) / 500.0f;
        std::vector<Convex_polygon> node_faces;
        node_faces.reserve(node.polygon_count);
        for (uint32_t k = 0; k < node.polygon_count; ++k)
        {
          const Convex_polygon& face = tree.polygons[static_cast<size_t>(node.first_polygon) + k];
          node_faces.push_back(face);
          view::append_mesh(faces, face_overlay_mesh(face, c_face_lift_m, c_face_color));
        }
        if (node.polygon_count <= 1)
        {
          if (node.polygon_count == 1)
            view::append_mesh(outlines, face_outline_mesh(node_faces[0], width, c_face_lift_m, c_outline_color));
        }
        else
          view::append_mesh(outlines, region_outline_mesh(node_faces, width, c_face_lift_m, c_outline_color));
      }

      if (annotate_cell)
      {
        const Bsp_layout_terminator& term = ui_layout.terminators[static_cast<size_t>(cell_term)];
        std::vector<Bsp_path_step>   path;
        if (bsp_path_to_terminator(ui_tree, term.parent, term.is_back, path))
          view::append_mesh(faces, solid_cell_overlay_mesh(ui_tree, path, world_min, world_max, c_solid_cell_color, c_face_lift_m));
      }
      else if (pick.polygon >= 0 && !tree_faces)
      {
        const Convex_polygon& face = tree.polygons[static_cast<size_t>(pick.polygon)];
        view::append_mesh(faces, face_overlay_mesh(face, c_face_lift_m, c_face_color));
        view::append_mesh(outlines,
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
        bsp_back_to_front(tree, camera.position, want_order);
      const int32_t want_highlight = (use_bsp_order && tree_faces) ? highlight : -1;
      if (mesh_dirty || shown_leaf || want_order != shown_order || want_highlight != shown_highlight)
      {
        shown = want_order.empty() ? world : view::polygons_in_bsp_order(tree, want_order);
        if (want_highlight >= 0)
          view::tint_bsp_node_highlight(tree, want_order, want_highlight, shown);
        mesh = build_mesh(shown);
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
    aux_view.draw_gui("Aux view", aux_nav,
                      [&](float sx, float sy, glm::vec3& out) -> bool
                      {
                        glm::vec3 origin, direction;
                        if (!aux_view.screen_ray(sx, sy, origin, direction))
                          return false;

                        if (!node_tree_ready)
                          return false;

                        Bsp_pick_ray ray;
                        ray.origin    = origin;
                        ray.direction = direction;
                        const Bsp_pick pick = bsp_pick_polygon(tree, ray);
                        if (pick.polygon < 0)
                          return false;

                        out = origin + direction * pick.distance_m;
                        return true;
                      });

    // Earth navigation feedback: an orbit ring while the left button drags, a pan cross for the right button, and a
    // marker where the orbit pivot lands on screen. The OS cursor is hidden while a glyph shows.
    {
      Nav_cursor_kind nav_kind = Nav_cursor_kind::None;
      if (!mouse_captured && orbit_lmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Left))
        nav_kind = Nav_cursor_kind::Orbit;
      else if (!mouse_captured && orbit_rmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Right))
        nav_kind = Nav_cursor_kind::Pan;
      if (nav_kind != Nav_cursor_kind::None)
      {
        const glm::vec4 pivot_clip = view_proj * glm::vec4(orbit_pivot, 1.0f);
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
    std::vector<Index_range>                 visible_storage;
    const std::vector<Index_range>*          visible_ptr = nullptr;
    std::array<Plane, c_frustum_plane_count> frustum{};
    if (use_leaf_view)
    {
      frustum                = frustum_planes(view_proj);
      const int32_t pvs_leaf = lock_render_set ? locked_leaf : camera_leaf;
      if (draw_portal_possible && debug_one_way_portal >= 0 &&
          static_cast<size_t>(debug_one_way_portal) < pvs_portals.portals.size())
      {
        const Portal_vis& pv = pvs_portals.portals[static_cast<size_t>(debug_one_way_portal)];
        cull_stats           = {};
        for (size_t leaf = 0; leaf < leaf_ranges.size(); ++leaf)
        {
          if (!pvs_get_bit(pv.possible, leaf))
            continue;

          ++cull_stats.pvs_count;
          if (leaf < leaf_tree.leaves.size() &&
              aabb_in_frustum(leaf_tree.leaves[leaf].bounds_min, leaf_tree.leaves[leaf].bounds_max, frustum))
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
        bsp_leaves_back_to_front(leaf_tree, camera.position, order);
        std::vector<uint8_t> keep(leaf_ranges.size(), 0);
        for (const Index_range& range : visible_storage)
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
      renderer.set_overlay(Overlay_slot::Hidden_leaves, Mesh{});
      renderer.set_overlay(Overlay_slot::Active_portals, Mesh{});
      renderer.set_overlay(Overlay_slot::Frustum, Mesh{});
      renderer.set_overlay(Overlay_slot::Frustum_edges, Mesh{});
    }
    else
    {
      // Aux only: the main camera sits inside this volume, so the same mesh would fill the scene pass.
      glm::vec3 player_center;
      glm::vec3 player_half;
      view::player_standing_aabb(camera.position, player_center, player_half);
      Mesh faces_aux = overlay_face_scene;
      view::append_mesh(faces_aux, aabb_overlay_mesh(player_center, player_half, c_player_aabb_color));
      renderer.set_overlay(Overlay_slot::Face, faces_aux, false);
      Mesh camera_lines = aabb_outline_mesh(player_center, player_half, c_camera_line_color,
                                            hairline_width_m(glm::length(aux_view.camera().position - camera.position)));
      if (aux_view.show_frustum() && aux_view.show_frustum_wireframe())
        view::append_mesh(camera_lines, frustum_outline_mesh(view_proj, c_camera_line_color, aux_view.camera().position));

      if (aux_view.show_frustum() && aux_view.show_frustum_fill())
        renderer.set_overlay(Overlay_slot::Frustum, frustum_overlay_mesh(view_proj, c_frustum_color), true,
                             aux_view.frustum_alpha());
      else
        renderer.set_overlay(Overlay_slot::Frustum, Mesh{});

      if (aux_view.show_active_portals())
      {
        std::vector<uint8_t> drawn_leaf(leaf_ranges.size(), 0);
        if (visible_ptr)
        {
          for (const Index_range& range : *visible_ptr)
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
        const std::array<Plane, c_frustum_plane_count>* split = (use_leaf_view && cull_portal_frustum) ? &frustum : nullptr;
        renderer.set_overlay(Overlay_slot::Active_portals,
                             active_portal_overlay_mesh(portal_set.portals, drawn_leaf, c_active_portal_color, c_face_lift_m,
                                                        split, c_active_miss_color),
                             true);
        view::append_mesh(camera_lines, active_portal_outline_mesh(portal_set.portals, drawn_leaf, c_active_edge_color,
                                                              c_face_lift_m, aux_view.camera().position,
                                                              aux_view.portal_edge_px(), split, c_active_miss_edge));
      }
      else
        renderer.set_overlay(Overlay_slot::Active_portals, Mesh{});
      std::vector<Convex_polygon> hidden;
      if (use_leaf_view && aux_view.show_hidden_leaves())
      {
        hidden = hidden_leaf_polygons(leaf_tree, leaf_ranges, visible_ptr, aux_view.hidden_leaf_color());
        if (aux_view.show_hidden_leaf_outlines())
          view::append_mesh(camera_lines, hidden_leaf_outline_mesh(hidden, aux_view.camera().position,
                                                              aux_view.hidden_leaf_outline_px(),
                                                              aux_view.hidden_leaf_outline_color(), c_face_lift_m));
      }
      renderer.set_overlay(Overlay_slot::Frustum_edges, camera_lines, true);
      if (use_leaf_view && aux_view.show_hidden_leaves())
        renderer.set_overlay(Overlay_slot::Hidden_leaves, build_mesh(hidden), true, aux_view.hidden_leaf_alpha());
      else
        renderer.set_overlay(Overlay_slot::Hidden_leaves, Mesh{});
    }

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
        renderer.draw_overlays(aux_pass, aux_vp, camera.position, aux_opts, Uniform_bank::Aux);
        aux_view.end_pass(aux_pass);
      }
    }

    if (aux_view.open())
      renderer.set_overlay(Overlay_slot::Face, overlay_face_scene, false);

    if (renderer.scene_color_view() && renderer.depth_view())
    {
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
      Ssao_options ssao_opts;
      ssao_opts.enabled  = ssao;
      ssao_opts.radius_m = ssao_radius_m;
      ssao_opts.bias_m   = ssao_bias_m;
      ssao_opts.strength = ssao_strength;
      renderer.resolve_scene(encoder, texture_view, view_proj, camera.position, ssao_opts);
    }

    // UI pass: ImGui's pipeline has no depth state, so it gets its own pass that keeps the scene's color.
    WGPURenderPassColorAttachment ui_color = {};
    ui_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    ui_color.loadOp     = (renderer.scene_color_view() && renderer.depth_view()) ? WGPULoadOp_Load : WGPULoadOp_Clear;
    ui_color.storeOp    = WGPUStoreOp_Store;
    ui_color.clearValue = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    ui_color.view       = texture_view;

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

#ifndef __EMSCRIPTEN__
  if (!viewer_prefs_path.empty())
  {
    view::Viewer_prefs prefs;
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
    prefs.color_portal_outline    = c_portal_outline_color;
    prefs.color_active_edge       = c_active_edge_color;
    prefs.color_active_miss       = c_active_miss_color;
    prefs.color_active_miss_edge  = c_active_miss_edge;
    view::save_viewer_prefs(viewer_prefs_path, prefs);
  }
#endif

  aux_view.shutdown();
  renderer.shutdown();
  platform::viewer_shutdown();
  return 0;
}
