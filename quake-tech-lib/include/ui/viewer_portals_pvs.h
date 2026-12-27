#pragma once

// Portals and PVS ImGui panel (lesson 06+, full app). World keeps leaf-tree compile stats only.

#include "imgui.h"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace qt
{

namespace ui
{

namespace Viewer_portals_pvs_style
{

constexpr uint32_t tut06_initial_tools     = 1u << 0;
constexpr uint32_t clipped_portal_ui       = 1u << 1;
constexpr uint32_t clipped_count_line      = 1u << 2;
constexpr uint32_t one_way_count           = 1u << 3;
constexpr uint32_t initial_oversized_count = 1u << 4;
constexpr uint32_t debug_one_way_slot      = 1u << 5;
constexpr uint32_t camera_leaf_portals     = 1u << 6;
constexpr uint32_t pvs_placeholder_all     = 1u << 7;
constexpr uint32_t pvs_lesson08_flood      = 1u << 8;
constexpr uint32_t pvs_compile_stats       = 1u << 9;
constexpr uint32_t cull_stats              = 1u << 10;
constexpr uint32_t lock_render_set         = 1u << 11;
constexpr uint32_t portal_frustum_cull     = 1u << 12;

} // namespace Viewer_portals_pvs_style

struct Viewer_portals_pvs_frame
{
  uint32_t style = 0;

  size_t clipped_portal_count    = 0;
  size_t one_way_portal_count    = 0;
  size_t initial_oversized_count = 0;
  size_t initial_only_count      = 0;

  bool*                 show_clipped_portals   = nullptr;
  bool*                 show_initial_oversized = nullptr;
  bool*                 show_initial_portals   = nullptr;
  bool*                 fill_all_initial       = nullptr;
  std::function<void()> on_portal_overlay_changed;

  std::function<void()> draw_debug_ui;

  size_t                           leaf_count          = 0;
  size_t                           pvs_visible_count   = 0;
  int32_t                          camera_leaf         = -1;
  bool*                            lock_render_set     = nullptr;
  bool*                            cull_portal_frustum = nullptr;
  bool                             use_leaf_view       = true;
  int32_t                          locked_leaf         = -1;
  size_t                           locked_range_count  = 0;
  std::function<void(bool locked)> on_lock_render_set_changed;

  float  pvs_compile_seconds   = 0.0f;
  size_t pvs_portals_processed = 0;
  size_t pvs_portals_total     = 0;
  bool   pvs_compile_cancelled = false;
  size_t pvs_bytes_raw         = 0;
  size_t pvs_bytes_rle         = 0;
  size_t pvs_visible_pairs     = 0;

  size_t cull_pvs_count     = 0;
  size_t cull_frustum_count = 0;
  size_t cull_portal_count  = 0;

  struct Camera_portal
  {
    uint32_t portal_index;
    int32_t  other_leaf;
  };
  const Camera_portal* camera_portals      = nullptr;
  size_t               camera_portal_count = 0;
};

void viewer_draw_portals_pvs_content(const Viewer_portals_pvs_frame& frame);

bool viewer_portals_pvs_window(bool& open, const Viewer_portals_pvs_frame& frame);

} // namespace ui

} // namespace qt