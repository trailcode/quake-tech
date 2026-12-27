#include <ui/viewer_world.h>

namespace qt
{

namespace ui
{

void viewer_world_mesh_counts(size_t polygons, size_t triangles)
{
  ImGui::Text("Polygons: %zu  Triangles: %zu", polygons, triangles);
}

void viewer_world_leaf_or_node_counts(bool use_leaf_view, size_t leaf_polygons, size_t leaf_triangles, size_t node_polygons,
                                      size_t node_triangles)
{
  if (use_leaf_view)
    ImGui::Text("Leaf polygons: %zu  Triangles: %zu", leaf_polygons, leaf_triangles);
  else
    ImGui::Text("Polygons: %zu  Triangles: %zu", node_polygons, node_triangles);
}

void viewer_draw_world_file(const Viewer_world_file& file)
{
  ImGui::Separator();
  ImGui::Text("Compiled world file");
  if (file.path != nullptr && file.path_n > 0)
  {
    ImGui::SetNextItemWidth(280.0f);
    ImGui::InputText("Path", file.path, static_cast<size_t>(file.path_n));
  }

  if (file.save && ImGui::Button("Save world"))
    file.save();

  ImGui::SameLine();
  if (file.load && ImGui::Button("Load world"))
    file.load();

  if (file.status != nullptr && file.status[0] != '\0')
    ImGui::TextWrapped("%s", file.status);

  if (file.check_ok)
    ImGui::TextDisabled("Validate: sealed and legal");
  else
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.3f, 1.0f), "%s", file.check_message != nullptr ? file.check_message : "");
}

void viewer_draw_node_bsp_content(Viewer_node_bsp_frame& frame)
{
  const uint32_t style = frame.style;
  const char*    balance_label =
      ((style & Viewer_node_bsp_style::balance_both_trees) != 0) ? "Balance weight (both trees)" : "Balance weight";

  if (frame.balance_weight != nullptr && ImGui::SliderFloat(balance_label, frame.balance_weight, 0.0f, 4.0f))
  {
    if (frame.on_balance_changed)
      frame.on_balance_changed();
  }

  if (frame.tree_ready)
  {
    ImGui::Text("Nodes %zu  depth %u  splits %zu", frame.node_count, frame.max_depth, frame.split_count);
    ImGui::Text("Polygons %zu -> %zu after splitting", frame.polygons_in, frame.polygons_out);
    ImGui::Text("Terminators: %zu empty, %zu solid", frame.empty_terminators, frame.solid_terminators);
    if (frame.use_bsp_order != nullptr)
      ImGui::Checkbox("Draw in BSP back-to-front order", frame.use_bsp_order);

    if (frame.depth_test != nullptr)
      ImGui::Checkbox("Depth test", frame.depth_test);

    if ((style & Viewer_node_bsp_style::node_view_hint) != 0)
      ImGui::TextDisabled("Turn the depth test off to see painter's order alone (node view only)");
    else
      ImGui::TextDisabled("Turn the depth test off to see painter's order alone");

    if ((style & Viewer_node_bsp_style::space_node_tree) != 0)
      ImGui::Text("Camera is in %s space (node tree)", frame.camera_in_solid ? "SOLID" : "empty");
    else
      ImGui::Text("Camera is in %s space", frame.camera_in_solid ? "SOLID" : "empty");

    if ((style & Viewer_node_bsp_style::line_of_sight) != 0 && frame.los_target != nullptr)
    {
      ImGui::DragFloat3("Line-of-sight target (m)", &frame.los_target->x, 0.05f);
      const bool clear = frame.los_clear ? frame.los_clear() : true;
      ImGui::Text("Line of sight to target: node tree %s", clear ? "clear" : "BLOCKED");
    }
    return;
  }

  if ((style & Viewer_node_bsp_style::lazy_oracle) != 0)
  {
    ImGui::TextDisabled("Node oracle not built yet (skipped on Generate).");
    if (ImGui::Button("Build node oracle") && frame.on_build_oracle)
      frame.on_build_oracle();
  }
}

bool viewer_node_bsp_window(bool& open, Viewer_node_bsp_frame& frame)
{
  ImGui::SetNextWindowPos(ImVec2(1320.0f, 34.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(420.0f, 280.0f), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin("Node BSP", &open))
  {
    ImGui::End();
    return false;
  }

  viewer_draw_node_bsp_content(frame);
  ImGui::End();
  return true;
}

void viewer_draw_leaf_bsp_content(Viewer_leaf_bsp_frame& frame)
{
  const uint32_t style = frame.style;

  if (frame.use_leaf_view != nullptr)
  {
    const char* label = ((style & Viewer_leaf_bsp_style::draw_pvs_leaves) != 0) ? "Draw the leaf tree (PVS leaves)"
                                                                                : "Draw the leaf tree (one draw per leaf)";
    if (ImGui::Checkbox(label, frame.use_leaf_view) && frame.on_use_leaf_view_changed)
      frame.on_use_leaf_view_changed();
  }

  if (frame.color_by_leaf != nullptr && ImGui::Checkbox("Color by leaf", frame.color_by_leaf) && frame.on_color_by_leaf)
    frame.on_color_by_leaf();

  if (frame.use_leaf_view != nullptr && *frame.use_leaf_view)
  {
    ImGui::TextDisabled("Leaves are convex, so the depth test alone orders them. No sorting is needed.");
    if ((style & Viewer_leaf_bsp_style::sort_leaves) != 0 && frame.sort_leaves != nullptr)
      ImGui::Checkbox("Sort leaves back-to-front (translucent)", frame.sort_leaves);
  }

  ImGui::Separator();
  ImGui::Text("Leaves %zu  nodes %zu  depth %u", frame.leaf_count, frame.node_count, frame.max_depth);
  ImGui::Text("Polygons %zu -> %zu after splitting", frame.polygons_in, frame.polygons_out);

  if (frame.camera_leaf >= 0)
  {
    if ((style & Viewer_leaf_bsp_style::camera_solid_line) != 0)
      ImGui::Text("Camera is in leaf %d (empty space)", frame.camera_leaf);
    else
      ImGui::Text("Camera leaf: %d (empty space)", frame.camera_leaf);
  }
  else if ((style & Viewer_leaf_bsp_style::camera_solid_line) != 0)
    ImGui::Text("Camera is in SOLID space");

  if ((style & Viewer_leaf_bsp_style::lock_render_set) != 0 && frame.lock_render_set != nullptr)
  {
    if (*frame.lock_render_set)
    {
      ImGui::Text("Leaf draw locked: %zu ranges (from leaf %d)", frame.locked_range_count, frame.locked_leaf);
      ImGui::TextDisabled("Lock freezes the current per-leaf index ranges; fly freely");
    }
    else
      ImGui::Text("Leaf draw: all %zu per-leaf ranges", frame.unlocked_range_count);

    if (ImGui::Checkbox("Lock render set (L)", frame.lock_render_set) && frame.on_lock_render_set_changed)
      frame.on_lock_render_set_changed(*frame.lock_render_set);

    if (*frame.lock_render_set)
    {
      if (frame.locked_leaf >= 0)
      {
        ImGui::TextDisabled("Frozen draw from leaf %d (%zu ranges); fly freely", frame.locked_leaf, frame.locked_range_count);
      }
      else
        ImGui::TextDisabled("Locked with full set (camera was in solid)");
    }
  }

  if ((style & Viewer_leaf_bsp_style::line_of_sight) != 0 && frame.camera_leaf >= 0)
  {
    const bool clear = frame.los_clear ? frame.los_clear() : true;
    ImGui::Text("Line of sight to target: leaf tree %s", clear ? "clear" : "BLOCKED");
  }
}

bool viewer_leaf_bsp_window(bool& open, Viewer_leaf_bsp_frame& frame)
{
  ImGui::SetNextWindowPos(ImVec2(1320.0f, 330.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(420.0f, 300.0f), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin("Leaf BSP", &open))
  {
    ImGui::End();
    return false;
  }

  viewer_draw_leaf_bsp_content(frame);
  ImGui::End();
  return true;
}

bool viewer_begin_csg_window(bool& open, const ImVec2& first_pos, const ImVec2& first_size)
{
  ImGui::SetNextWindowPos(first_pos, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(first_size, ImGuiCond_FirstUseEver);
  return ImGui::Begin("CSG", &open);
}

void viewer_end_csg_window() { ImGui::End(); }

void viewer_draw_csg_compile_stats(const Viewer_csg_compile_stats& stats)
{
  ImGui::Text("Brush %.2f ms  clip %.2f ms  faces %zu", stats.brush_ms, stats.clip_ms, stats.fragment_count);
  ImGui::Text("CSG compile leaf %.2f ms  portal %.2f ms  PVS %.2f ms", stats.leaf_ms, stats.portal_ms, stats.pvs_ms);
  ImGui::Text("CSG leaves %zu  portals %zu  PVS pairs %zu  sealed %s", stats.leaf_count, stats.portal_count,
              stats.pvs_visible_pairs, stats.sealed ? "yes" : "no");
  if (stats.sealed)
    return;

  ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", stats.validate_message != nullptr ? stats.validate_message : "");
}

} // namespace ui

} // namespace qt
