#include <ui/bsp_tree.h> // lesson 04

#include "imgui.h"

#include <cstdio>
#include <string>

namespace qt
{

namespace
{
constexpr ImU32 c_col_edge        = IM_COL32(120, 120, 130, 255);
constexpr ImU32 c_col_path        = IM_COL32(255, 160, 40, 255);
constexpr ImU32 c_col_node        = IM_COL32(60, 70, 95, 255);
constexpr ImU32 c_col_node_view   = IM_COL32(50, 150, 85, 255);
constexpr ImU32 c_col_empty       = IM_COL32(45, 110, 70, 255);
constexpr ImU32 c_col_solid       = IM_COL32(140, 50, 50, 255);
constexpr ImU32 c_col_highlight   = IM_COL32(255, 235, 60, 255);
constexpr ImU32 c_col_subtree     = IM_COL32(80, 220, 240, 255);
constexpr ImU32 c_col_pick        = IM_COL32(255, 90, 220, 255);
constexpr ImU32 c_col_text        = IM_COL32(245, 245, 245, 255);

struct Tree_view_map_
{
  ImVec2 origin;
  float  slot_px{0.0f};
  float  row_px{0.0f};
  float  margin{0.0f};
  float  content_w{0.0f};
  bool   rotate_ccw{false};
};

ImVec2 to_screen_(const Tree_view_map_& map, const glm::vec2& slot_row)
{
  const float x = slot_row.x * map.slot_px;
  const float y = slot_row.y * map.row_px;
  if (!map.rotate_ccw)
    return ImVec2(map.origin.x + map.margin + x, map.origin.y + map.margin + y);

  // CCW 90 in Y-down screen space: (x, y) -> (y, content_w - x). Root moves to the left.
  return ImVec2(map.origin.x + map.margin + y, map.origin.y + map.margin + (map.content_w - x));
}

// "0F 1B 4F -> empty": the camera's walk down the tree.
std::string path_text_(const std::vector<Bsp_path_step>& path, int32_t terminator)
{
  std::string text;
  char        buf[32];
  for (const Bsp_path_step& step : path)
  {
    std::snprintf(buf, sizeof(buf), "%d%c ", step.node, step.went_back ? 'B' : 'F');
    text += buf;
  }
  text += (terminator == c_child_solid) ? "-> SOLID" : "-> empty";
  return text;
}

void tooltip_node_(const Bsp_tree_view_frame& f, int32_t node_index)
{
  const Bsp_tree& tree = *f.tree;
  const Bsp_node& node = tree.nodes[static_cast<size_t>(node_index)];
  const Plane&    pl   = tree.planes[static_cast<size_t>(node.plane)];

  const float eye_d = pl.signed_distance(f.eye);
  ImGui::BeginTooltip();
  ImGui::Text("Node %d  (depth %u)", node_index, node.depth);
  ImGui::Text("Plane normal (%.2f, %.2f, %.2f)  d %.2f", pl.normal.x, pl.normal.y, pl.normal.z, pl.distance);
  ImGui::Text("Polygons on this node: %u", node.polygon_count);

  const std::vector<uint8_t> sub = bsp_subtree_nodes(tree, node_index);
  size_t                     sub_nodes = 0, sub_polys = 0;
  for (size_t n = 0; n < sub.size(); ++n)
  {
    if (sub[n])
    {
      ++sub_nodes;
      sub_polys += tree.nodes[n].polygon_count;
    }
  }
  ImGui::Text("Subtree: %zu nodes, %zu polygons", sub_nodes, sub_polys);
  ImGui::Text("Camera is %s the plane (%.2f m)", eye_d >= 0.0f ? "in front of" : "behind", eye_d);
  const bool in_view = f.in_view != nullptr && static_cast<size_t>(node_index) < f.in_view->size() && (*f.in_view)[static_cast<size_t>(node_index)];
  ImGui::Text("Faces the camera and in the view frustum: %s", in_view ? "yes" : "no");
  ImGui::EndTooltip();
}

void tooltip_terminator_(const Bsp_tree_view_frame& f, const Bsp_layout_terminator& term)
{
  ImGui::BeginTooltip();
  if (term.solid)
    ImGui::Text("Solid terminator (S)");
  else
    ImGui::Text("Empty terminator (E)");
  ImGui::Text("Parent node %d via %s child", term.parent, term.is_back ? "back" : "front");
  if (term.solid)
    ImGui::TextUnformatted("Enable Solid S annotate to light parent faces and/or the solid cell.");
  ImGui::EndTooltip();
}

void draw_bsp_tree_options_(Bsp_tree_view_state& state, const Bsp_tree_view_frame& f)
{
  if (!state.options_open)
    return;

  ImGui::SetNextWindowPos(ImVec2(32.0f, 80.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(340.0f, 0.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowBgAlpha(1.0f);
  if (!ImGui::Begin("BSP tree options", &state.options_open))
  {
    ImGui::End();
    return;
  }

  ImGui::SetNextItemWidth(180.0f);
  ImGui::SliderFloat("Zoom", &state.zoom, 0.4f, 2.0f, "%.2f");
  ImGui::SetNextItemWidth(180.0f);
  ImGui::SliderFloat("Compact", &state.compact, 0.45f, 1.0f, "%.2f");
  ImGui::Checkbox("Rotate CCW", &state.rotate_ccw);
  if (ImGui::Button("Unpin"))
    state.pinned_node = -1;

  if (f.after_legend != nullptr)
    f.after_legend(f.after_legend_user);

  ImGui::TextUnformatted("Solid S annotate:");
  ImGui::Checkbox("Parent faces", &state.annotate_solid_faces);
  ImGui::Checkbox("Solid cell", &state.annotate_solid_cell);
  ImGui::TextDisabled("Hover a solid S to annotate parent faces and/or the solid cell.");
  ImGui::End();
}
} // namespace

int32_t draw_bsp_tree_window(Bsp_tree_view_state& state, const Bsp_tree_view_frame& f)
{
  state.hovered_terminator = -1;
  int32_t highlight        = state.pinned_node;
  if (state.open)
  {
    ImGui::SetNextWindowSize(ImVec2(760, 440), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(320.0f, 200.0f), ImVec2(1100.0f, 720.0f));
    if (ImGui::Begin("BSP tree", &state.open))
    {
      const Bsp_tree&   tree   = *f.tree;
      const Bsp_layout& layout = *f.layout;

      if (state.rotate_ccw)
        ImGui::Text("Nodes %zu, depth %u. Front children go down, back children go up.", tree.nodes.size(), tree.stats.max_depth);
      else
        ImGui::Text("Nodes %zu, depth %u. Front children go left, back children go right.", tree.nodes.size(), tree.stats.max_depth);
      ImGui::TextColored(ImColor(c_col_path), "Camera path:");
      ImGui::SameLine();
      ImGui::TextUnformatted(path_text_(*f.camera_path, f.camera_terminator).c_str());
      ImGui::TextColored(ImColor(c_col_node_view), "Green");
      ImGui::SameLine(0.0f, 4.0f);
      ImGui::TextUnformatted("= faces the camera and is in the frustum   ");
      ImGui::SameLine();
      ImGui::TextColored(ImColor(c_col_empty), "E");
      ImGui::SameLine(0.0f, 4.0f);
      ImGui::TextUnformatted("empty  ");
      ImGui::SameLine();
      ImGui::TextColored(ImColor(c_col_solid), "S");
      ImGui::SameLine(0.0f, 4.0f);
      ImGui::TextUnformatted("solid");
      const char* hover_help = (f.hover_help != nullptr && *f.hover_help != nullptr)
                                   ? *f.hover_help
                                   : "Hover a node to light its polygons in 3D (turn on BSP order). Click to pin; click again to unpin.";
      ImGui::TextDisabled("%s", hover_help);
      if (f.picked_node >= 0)
        ImGui::TextColored(ImColor(c_col_pick), "Pointing at a face of node %d (magenta ring)", f.picked_node);
      else
        ImGui::TextDisabled("Free the mouse (Esc) and point at a wall to find the node that owns it.");

      if (tree.nodes.empty())
      {
        ImGui::TextUnformatted("No nodes: the world has no geometry.");
      }
      else
      {
        const float ui       = ImGui::GetFontSize() / 12.0f; // follows the DPI font scale
        const float pack     = state.compact;
        const float slot_px  = 28.0f * ui * state.zoom * pack;
        const float row_px   = 50.0f * ui * state.zoom * pack;
        const float node_r   = 11.0f * ui * state.zoom;
        const float term_h   = 7.0f * ui * state.zoom;
        const float margin   = 24.0f * ui;

        if (ImGui::BeginChild("bsp_canvas", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
        {
          // ChildBg is transparent, so the 3D view shows through. ImGui often keeps HoveredWindow on the parent
          // "BSP tree" pane over that empty child, so a plain IsWindowHovered()/IsItemHovered() on the canvas never
          // fires ("pane gets the mouse, nodes do not"). RootWindow|ChildWindows accepts hover on any window in this
          // hierarchy; the child rect gate keeps title-bar / radio-button hovers from picking nodes. RectOnly on the
          // InvisibleButton covers the tooltip / active-item cases.
          const ImVec2 origin    = ImGui::GetCursorScreenPos();
          const float  content_w = layout.width_slots * slot_px;
          const float  content_h = static_cast<float>(layout.rows) * row_px;
          const ImVec2 canvas    = state.rotate_ccw ? ImVec2(content_h + 2.0f * margin, content_w + 2.0f * margin)
                                                    : ImVec2(content_w + 2.0f * margin, content_h + 2.0f * margin);
          ImGui::InvisibleButton("bsp_canvas_hit", canvas);
          const bool can_hit_item = ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly);
          const bool can_hit_hier = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootWindow | ImGuiHoveredFlags_ChildWindows |
                                                           ImGuiHoveredFlags_AllowWhenBlockedByPopup |
                                                           ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
          ImDrawList* dl = ImGui::GetWindowDrawList();

          Tree_view_map_ map;
          map.origin     = origin;
          map.slot_px    = slot_px;
          map.row_px     = row_px;
          map.margin     = margin;
          map.content_w  = content_w;
          map.rotate_ccw = state.rotate_ccw;

          auto node_screen = [&](size_t n) { return to_screen_(map, layout.node_pos[n]); };

          // Hit test first, so the highlight decides how everything below is drawn. Nodes win over terminators.
          int32_t hovered      = -1;
          int32_t hovered_term = -1;
          if (can_hit_item || can_hit_hier)
          {
            const ImVec2 mouse = ImGui::GetMousePos();
            const ImVec2 r0    = ImGui::GetWindowPos();
            const ImVec2 r1(r0.x + ImGui::GetWindowSize().x, r0.y + ImGui::GetWindowSize().y);
            if (mouse.x >= r0.x && mouse.x < r1.x && mouse.y >= r0.y && mouse.y < r1.y)
            {
              for (size_t n = 0; n < tree.nodes.size(); ++n)
              {
                const ImVec2 c  = node_screen(n);
                const float  dx = mouse.x - c.x;
                const float  dy = mouse.y - c.y;
                if (dx * dx + dy * dy <= (node_r + 2.0f) * (node_r + 2.0f))
                  hovered = static_cast<int32_t>(n);
              }
              if (hovered < 0)
              {
                const float pad = term_h + 2.0f;
                for (size_t t = 0; t < layout.terminators.size(); ++t)
                  if (const ImVec2 c = to_screen_(map, layout.terminators[t].pos);
                      mouse.x >= c.x - pad && mouse.x <= c.x + pad && mouse.y >= c.y - pad && mouse.y <= c.y + pad)
                    hovered_term = static_cast<int32_t>(t);
              }
            }
          }
          state.hovered_terminator = hovered_term;
          if (hovered >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            state.pinned_node = (state.pinned_node == hovered) ? -1 : hovered;
          else if (hovered_term >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
          {
            // Clicking S/E pins the parent node (terminators have no node index of their own).
            const int32_t parent = layout.terminators[static_cast<size_t>(hovered_term)].parent;
            if (parent >= 0)
              state.pinned_node = (state.pinned_node == parent) ? -1 : parent;
          }
          if (hovered >= 0)
            highlight = hovered;
          else if (hovered_term >= 0)
            highlight = layout.terminators[static_cast<size_t>(hovered_term)].parent;
          else
            highlight = state.pinned_node;

          std::vector<uint8_t> subtree;
          if (highlight >= 0)
            subtree = bsp_subtree_nodes(tree, highlight);

          // Which nodes and which terminator link are on the camera's path.
          std::vector<uint8_t> on_path(tree.nodes.size(), 0);
          for (const Bsp_path_step& step : *f.camera_path)
            on_path[static_cast<size_t>(step.node)] = 1;
          auto link_on_path = [&](int32_t parent, bool is_back)
          {
            for (const Bsp_path_step& step : *f.camera_path)
            {
              if (step.node == parent && step.went_back == is_back)
                return true;
            }
            return false;
          };

          // Edges: node -> node.
          for (size_t n = 0; n < tree.nodes.size(); ++n)
          {
            const Bsp_node& node = tree.nodes[n];
            const int32_t   kids[2] = {node.front, node.back};
            for (int side = 0; side < 2; ++side)
            {
              if (kids[side] < 0)
                continue;

              const bool on = link_on_path(static_cast<int32_t>(n), side == 1);
              dl->AddLine(node_screen(n), node_screen(static_cast<size_t>(kids[side])), on ? c_col_path : c_col_edge, on ? 3.0f : 1.5f);
            }
          }

          // Scale the loaded DroidSans with zoom so node numbers and E/S marks stay inside the glyphs.
          ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * state.zoom);

          // Terminators and their edges.
          for (size_t ti = 0; ti < layout.terminators.size(); ++ti)
          {
            const Bsp_layout_terminator& t = layout.terminators[ti];
            const ImVec2                 p = to_screen_(map, t.pos);
            if (t.parent >= 0)
            {
              const bool on = link_on_path(t.parent, t.is_back);
              dl->AddLine(node_screen(static_cast<size_t>(t.parent)), p, on ? c_col_path : c_col_edge, on ? 3.0f : 1.5f);
            }
            const ImVec2 lo(p.x - term_h, p.y - term_h);
            const ImVec2 hi(p.x + term_h, p.y + term_h);
            dl->AddRectFilled(lo, hi, t.solid ? c_col_solid : c_col_empty, 2.0f);
            if (t.parent >= 0 && link_on_path(t.parent, t.is_back))
              dl->AddRect(lo, hi, c_col_path, 2.0f, 0, 3.0f);

            if (static_cast<int32_t>(ti) == hovered_term)
              dl->AddRect(ImVec2(lo.x - 2.0f, lo.y - 2.0f), ImVec2(hi.x + 2.0f, hi.y + 2.0f), c_col_highlight, 2.0f, 0, 2.5f);

            const char*  s  = t.solid ? "S" : "E";
            const ImVec2 sz = ImGui::CalcTextSize(s);
            dl->AddText(ImVec2(p.x - sz.x * 0.5f, p.y - sz.y * 0.5f), c_col_text, s);
          }

          // Nodes on top.
          for (size_t n = 0; n < tree.nodes.size(); ++n)
          {
            const ImVec2 c        = node_screen(n);
            const bool   in_view  = f.in_view != nullptr && n < f.in_view->size() && (*f.in_view)[n];
            dl->AddCircleFilled(c, node_r, in_view ? c_col_node_view : c_col_node);
            if (on_path[n])
              dl->AddCircle(c, node_r, c_col_path, 0, 3.0f);

            if (!subtree.empty() && subtree[n])
              dl->AddCircle(c, node_r + 3.0f, static_cast<int32_t>(n) == highlight ? c_col_highlight : c_col_subtree, 0, 2.0f);

            if (static_cast<int32_t>(n) == f.picked_node)
              dl->AddCircle(c, node_r + 6.0f, c_col_pick, 0, 2.5f);

            char label[16];
            std::snprintf(label, sizeof(label), "%zu", n);
            const ImVec2 sz = ImGui::CalcTextSize(label);
            dl->AddText(ImVec2(c.x - sz.x * 0.5f, c.y - sz.y * 0.5f), c_col_text, label);
          }

          ImGui::PopFont();

          if (hovered >= 0)
            tooltip_node_(f, hovered);
          else if (hovered_term >= 0)
            tooltip_terminator_(f, layout.terminators[static_cast<size_t>(hovered_term)]);
        }
        ImGui::EndChild();
      }
    }
    ImGui::End();
  }

  draw_bsp_tree_options_(state, f);
  return highlight;
}

} // namespace qt
