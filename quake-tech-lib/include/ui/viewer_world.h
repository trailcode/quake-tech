#pragma once

// World, Node BSP, Leaf BSP, and CSG ImGui panes. Tutorials fill a frame; this file draws the shared widgets.

#include "imgui.h"

#include <cstddef>
#include <cstdint>
#include <functional>

#include <glm/glm.hpp>

namespace qt
{

namespace ui
{

void viewer_world_mesh_counts(size_t polygons, size_t triangles);

void viewer_world_leaf_or_node_counts(bool use_leaf_view, size_t leaf_polygons, size_t leaf_triangles, size_t node_polygons,
                                      size_t node_triangles);

struct Viewer_world_file
{
  char*                 path          = nullptr;
  int                   path_n        = 0;
  const char*           status        = nullptr;
  bool                  check_ok      = true;
  const char*           check_message = nullptr;
  std::function<void()> save;
  std::function<void()> load;
};

void viewer_draw_world_file(const Viewer_world_file& file);

namespace Viewer_node_bsp_style
{

constexpr uint32_t balance_both_trees = 1u << 0;
constexpr uint32_t node_view_hint     = 1u << 1;
constexpr uint32_t space_node_tree    = 1u << 2;
constexpr uint32_t lazy_oracle        = 1u << 3;
constexpr uint32_t line_of_sight      = 1u << 4;

} // namespace Viewer_node_bsp_style

struct Viewer_node_bsp_frame
{
  uint32_t              style          = 0;
  float*                balance_weight = nullptr;
  std::function<void()> on_balance_changed;
  bool                  tree_ready = true;
  std::function<void()> on_build_oracle;
  size_t                node_count        = 0;
  uint32_t              max_depth         = 0;
  size_t                split_count       = 0;
  size_t                polygons_in       = 0;
  size_t                polygons_out      = 0;
  size_t                empty_terminators = 0;
  size_t                solid_terminators = 0;
  bool*                 use_bsp_order     = nullptr;
  bool*                 depth_test        = nullptr;
  bool                  camera_in_solid   = false;
  glm::vec3*            los_target        = nullptr;
  std::function<bool()> los_clear;
};

template <typename Stats> void viewer_node_bsp_stats(Viewer_node_bsp_frame& frame, const Stats& stats)
{
  frame.node_count        = stats.node_count;
  frame.max_depth         = stats.max_depth;
  frame.split_count       = stats.split_count;
  frame.polygons_in       = stats.polygons_in;
  frame.polygons_out      = stats.polygons_out;
  frame.empty_terminators = stats.empty_terminators;
  frame.solid_terminators = stats.solid_terminators;
}

void viewer_draw_node_bsp_content(Viewer_node_bsp_frame& frame);

bool viewer_node_bsp_window(bool& open, Viewer_node_bsp_frame& frame);

namespace Viewer_leaf_bsp_style
{

constexpr uint32_t draw_one_per_leaf = 1u << 0;
constexpr uint32_t draw_pvs_leaves   = 1u << 1;
constexpr uint32_t sort_leaves       = 1u << 2;
constexpr uint32_t camera_solid_line = 1u << 3;
constexpr uint32_t lock_render_set   = 1u << 4;
constexpr uint32_t line_of_sight     = 1u << 5;

} // namespace Viewer_leaf_bsp_style

struct Viewer_leaf_bsp_frame
{
  uint32_t                         style         = 0;
  bool*                            use_leaf_view = nullptr;
  std::function<void()>            on_use_leaf_view_changed;
  bool*                            color_by_leaf = nullptr;
  std::function<void()>            on_color_by_leaf;
  bool*                            sort_leaves          = nullptr;
  size_t                           leaf_count           = 0;
  size_t                           node_count           = 0;
  uint32_t                         max_depth            = 0;
  size_t                           polygons_in          = 0;
  size_t                           polygons_out         = 0;
  int32_t                          camera_leaf          = -1;
  bool*                            lock_render_set      = nullptr;
  int32_t                          locked_leaf          = -1;
  size_t                           locked_range_count   = 0;
  size_t                           unlocked_range_count = 0;
  std::function<void(bool locked)> on_lock_render_set_changed;
  std::function<bool()>            los_clear;
};

template <typename Stats> void viewer_leaf_bsp_stats(Viewer_leaf_bsp_frame& frame, const Stats& stats)
{
  frame.leaf_count   = stats.leaf_count;
  frame.node_count   = stats.node_count;
  frame.max_depth    = stats.max_depth;
  frame.polygons_in  = stats.polygons_in;
  frame.polygons_out = stats.polygons_out;
}

void viewer_draw_leaf_bsp_content(Viewer_leaf_bsp_frame& frame);

bool viewer_leaf_bsp_window(bool& open, Viewer_leaf_bsp_frame& frame);

bool viewer_begin_csg_window(bool& open, const ImVec2& first_pos = ImVec2(406.0f, 250.0f),
                             const ImVec2& first_size = ImVec2(460.0f, 420.0f));

void viewer_end_csg_window();

struct Viewer_csg_compile_stats
{
  double      brush_ms          = 0.0;
  double      clip_ms           = 0.0;
  size_t      fragment_count    = 0;
  double      leaf_ms           = 0.0;
  double      portal_ms         = 0.0;
  double      pvs_ms            = 0.0;
  size_t      leaf_count        = 0;
  size_t      portal_count      = 0;
  size_t      pvs_visible_pairs = 0;
  bool        sealed            = true;
  const char* validate_message  = nullptr;
};

void viewer_draw_csg_compile_stats(const Viewer_csg_compile_stats& stats);

template <typename Timings> void viewer_csg_compile_stats_from(Viewer_csg_compile_stats& out, const Timings& timings)
{
  out.brush_ms          = timings.brush_ms;
  out.clip_ms           = timings.clip_ms;
  out.fragment_count    = timings.fragment_count;
  out.leaf_ms           = timings.leaf_ms;
  out.portal_ms         = timings.portal_ms;
  out.pvs_ms            = timings.pvs_ms;
  out.leaf_count        = timings.leaf_count;
  out.portal_count      = timings.portal_count;
  out.pvs_visible_pairs = timings.pvs_visible_pairs;
  out.sealed            = timings.sealed;
  out.validate_message  = timings.validate_message.c_str();
}

} // namespace ui

} // namespace qt
