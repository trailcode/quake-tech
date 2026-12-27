#include <ui/viewer_portals_pvs.h>

namespace qt
{

namespace ui
{

using namespace Viewer_portals_pvs_style;

static void overlay_refresh(const Viewer_portals_pvs_frame& frame)
{
  if (frame.on_portal_overlay_changed)
    frame.on_portal_overlay_changed();
}

void viewer_draw_portals_pvs_content(const Viewer_portals_pvs_frame& frame)
{
  const uint32_t style = frame.style;

  if ((style & tut06_initial_tools) != 0)
  {
    if (frame.show_initial_portals && ImGui::Checkbox("Show initial portals", frame.show_initial_portals))
      overlay_refresh(frame);

    if (frame.show_initial_portals && *frame.show_initial_portals)
    {
      if (frame.fill_all_initial && ImGui::Checkbox("Fill all portal sheets", frame.fill_all_initial))
        overlay_refresh(frame);
      ImGui::TextDisabled("Initial portals are oversized node planes (lesson 07 clips them). Edges by default;");
      ImGui::TextDisabled("tree/FPV highlight fills one portal. Fill-all shows the stacked cyan sheets.");
    }
  }

  if ((style & clipped_count_line) != 0 || frame.initial_only_count > 0)
  {
    if (frame.initial_only_count > 0 && (style & clipped_count_line) == 0)
      ImGui::Text("Initial portals: %zu (one per node)", frame.initial_only_count);
    else if ((style & one_way_count) != 0)
    {
      ImGui::Text("Portals: %zu clipped  (%zu one-way)  (%zu initial oversized)", frame.clipped_portal_count,
                  frame.one_way_portal_count, frame.initial_oversized_count);
    }
    else
    {
      ImGui::Text("Portals: %zu clipped  (%zu initial oversized)", frame.clipped_portal_count, frame.initial_oversized_count);
    }
  }

  if ((style & clipped_portal_ui) != 0)
  {
    if (frame.show_clipped_portals && ImGui::Checkbox("Show clipped portals", frame.show_clipped_portals))
      overlay_refresh(frame);

    ImGui::SameLine();
    if (frame.show_initial_oversized && ImGui::Checkbox("Show initial portals", frame.show_initial_oversized))
      overlay_refresh(frame);
    ImGui::TextDisabled("Clipped = cyan fills with white edges at openings. Initial = purple sheets.");
  }

  if ((style & debug_one_way_slot) != 0 && frame.draw_debug_ui)
    frame.draw_debug_ui();

  if (frame.camera_leaf >= 0)
    ImGui::Text("Camera leaf: %d (empty space)", frame.camera_leaf);
  else
    ImGui::Text("Camera leaf: none (SOLID space; nothing is drawn)");

  if (frame.lock_render_set && *frame.lock_render_set && frame.locked_leaf >= 0)
  {
    ImGui::Text("PVS locked: %zu of %zu leaves (from leaf %d)", frame.pvs_visible_count, frame.leaf_count, frame.locked_leaf);
  }
  else if ((style & pvs_lesson08_flood) != 0)
  {
    ImGui::Text("PVS draws %zu of %zu leaves (lesson 08 flood)", frame.pvs_visible_count, frame.leaf_count);
  }
  else if ((style & pvs_placeholder_all) != 0)
  {
    ImGui::Text("PVS draws %zu of %zu leaves (placeholder: all)", frame.pvs_visible_count, frame.leaf_count);
  }
  else
  {
    ImGui::Text("PVS draws %zu of %zu leaves", frame.pvs_visible_count, frame.leaf_count);
  }

  if ((style & cull_stats) != 0)
  {
    ImGui::Text("Cull: PVS %zu  frustum %zu  portal %zu  drawn %zu", frame.cull_pvs_count, frame.cull_frustum_count,
                frame.cull_portal_count, frame.cull_portal_count);
  }

  if ((style & portal_frustum_cull) != 0 && frame.use_leaf_view && frame.cull_portal_frustum != nullptr)
  {
    ImGui::Checkbox("Portal frustum cull", frame.cull_portal_frustum);
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("Keep a leaf only if it is the camera leaf (or the locked PVS leaf) or at least one\n"
                        "of its portals meets the view cone (sides and far; near is ignored so a close\n"
                        "doorway still counts). Off by default. Not a portal-chain clip.");
  }

  if ((style & pvs_compile_stats) != 0)
  {
    ImGui::Text("PVS compile: %.3f s  portals %zu/%zu%s", frame.pvs_compile_seconds, frame.pvs_portals_processed,
                frame.pvs_portals_total, frame.pvs_compile_cancelled ? " (cancelled)" : "");
    ImGui::Text("PVS size: %zu raw bytes, %zu RLE bytes", frame.pvs_bytes_raw, frame.pvs_bytes_rle);
    const size_t all_pairs = frame.leaf_count * frame.leaf_count;
    ImGui::Text("PVS pairs: %zu of %zu (all-ones would be %zu)", frame.pvs_visible_pairs, all_pairs, all_pairs);
  }

  if ((style & camera_leaf_portals) != 0 && frame.camera_leaf >= 0 && frame.camera_portals != nullptr)
  {
    ImGui::Text("Camera leaf portals: %zu", frame.camera_portal_count);
    for (size_t i = 0; i < frame.camera_portal_count; ++i)
    {
      const Viewer_portals_pvs_frame::Camera_portal& cp = frame.camera_portals[i];
      ImGui::Text("  portal %u -> leaf %d", cp.portal_index, cp.other_leaf);
    }
  }

  if ((style & lock_render_set) != 0 && frame.lock_render_set != nullptr)
  {
    if (ImGui::Checkbox("Lock render set (L)", frame.lock_render_set))
    {
      if (frame.on_lock_render_set_changed)
        frame.on_lock_render_set_changed(*frame.lock_render_set);
    }

    if (*frame.lock_render_set)
    {
      if (frame.locked_leaf >= 0)
      {
        ImGui::TextDisabled("Frozen PVS from leaf %d (%zu ranges); fly freely", frame.locked_leaf, frame.locked_range_count);
      }
      else
        ImGui::TextDisabled("Locked with empty set (camera was in solid)");
    }
  }
}

bool viewer_portals_pvs_window(bool& open, const Viewer_portals_pvs_frame& frame)
{
  ImGui::SetNextWindowPos(ImVec2(876.0f, 34.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(420.0f, 520.0f), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin("Portals & PVS", &open))
  {
    ImGui::End();
    return false;
  }

  viewer_draw_portals_pvs_content(frame);
  ImGui::End();
  return true;
}

} // namespace ui

} // namespace qt