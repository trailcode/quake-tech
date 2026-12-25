#include <ui/nav_cursor.h> // lesson 02

#include <cmath>

namespace qt
{

namespace
{
constexpr float c_pi = 3.14159265f;

const ImU32 c_dark  = IM_COL32(0, 0, 0, 210);
const ImU32 c_light = IM_COL32(255, 255, 255, 240);

void arrow_head_(ImDrawList* dl, const ImVec2& tip, const ImVec2& dir, float size, ImU32 color)
{
  // dir is a unit vector pointing the way the arrow points.
  const ImVec2 side(-dir.y, dir.x);
  const ImVec2 a(tip.x - dir.x * size + side.x * size * 0.6f, tip.y - dir.y * size + side.y * size * 0.6f);
  const ImVec2 b(tip.x - dir.x * size - side.x * size * 0.6f, tip.y - dir.y * size - side.y * size * 0.6f);
  dl->AddTriangleFilled(tip, a, b, color);
}

void draw_orbit_(ImDrawList* dl, const ImVec2& c)
{
  const float   rx   = 15.0f;
  const float   ry   = 7.0f;
  constexpr int segs = 40;

  // Ring as a polyline, dark underlay first so the glyph reads on any background.
  for (int pass = 0; pass < 2; ++pass)
  {
    const ImU32 color = pass == 0 ? c_dark : c_light;
    const float w     = pass == 0 ? 4.0f : 2.0f;
    for (int i = 0; i < segs; ++i)
    {
      const float t0 = 2.0f * c_pi * static_cast<float>(i) / segs;
      const float t1 = 2.0f * c_pi * static_cast<float>(i + 1) / segs;
      dl->AddLine(ImVec2(c.x + rx * std::cos(t0), c.y + ry * std::sin(t0)),
                  ImVec2(c.x + rx * std::cos(t1), c.y + ry * std::sin(t1)), color, w);
    }
  }

  // Arrow heads at both ends of the horizontal axis, pointing around the ring (counter-clockwise on screen).
  const ImVec2 right_tip(c.x + rx, c.y);
  const ImVec2 left_tip(c.x - rx, c.y);
  const float  s = 5.5f;
  arrow_head_(dl, ImVec2(right_tip.x + 1.0f, right_tip.y - 3.0f), ImVec2(0.0f, -1.0f), s + 2.0f, c_dark);
  arrow_head_(dl, ImVec2(left_tip.x - 1.0f, left_tip.y + 3.0f), ImVec2(0.0f, 1.0f), s + 2.0f, c_dark);
  arrow_head_(dl, ImVec2(right_tip.x + 1.0f, right_tip.y - 3.0f), ImVec2(0.0f, -1.0f), s, c_light);
  arrow_head_(dl, ImVec2(left_tip.x - 1.0f, left_tip.y + 3.0f), ImVec2(0.0f, 1.0f), s, c_light);

  dl->AddCircleFilled(c, 3.0f, c_dark);
  dl->AddCircleFilled(c, 1.8f, c_light);
}

void draw_pan_(ImDrawList* dl, const ImVec2& c)
{
  const float  len     = 13.0f;
  const ImVec2 dirs[4] = {ImVec2(1.0f, 0.0f), ImVec2(-1.0f, 0.0f), ImVec2(0.0f, 1.0f), ImVec2(0.0f, -1.0f)};
  for (int pass = 0; pass < 2; ++pass)
  {
    const ImU32 color = pass == 0 ? c_dark : c_light;
    const float w     = pass == 0 ? 4.0f : 2.0f;
    const float head  = pass == 0 ? 7.5f : 5.5f;
    for (const ImVec2& d : dirs)
    {
      const ImVec2 tip(c.x + d.x * len, c.y + d.y * len);
      dl->AddLine(c, ImVec2(tip.x - d.x * 2.0f, tip.y - d.y * 2.0f), color, w);
      arrow_head_(dl, tip, d, head, color);
    }
  }
}
} // namespace

void draw_nav_cursor(Nav_cursor_kind kind, const ImVec2& pos)
{
  if (kind == Nav_cursor_kind::None)
    return;
  else
  {
    ImGui::SetMouseCursor(ImGuiMouseCursor_None);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (kind == Nav_cursor_kind::Orbit)
      draw_orbit_(dl, pos);
    else
      draw_pan_(dl, pos);
  }
}

void draw_pivot_marker(const ImVec2& pos)
{
  ImDrawList*  dl     = ImGui::GetForegroundDrawList();
  const float  r      = 7.0f;
  const ImVec2 pts[4] = {ImVec2(pos.x, pos.y - r), ImVec2(pos.x + r, pos.y), ImVec2(pos.x, pos.y + r),
                         ImVec2(pos.x - r, pos.y)};
  dl->AddPolyline(pts, 4, c_dark, ImDrawFlags_Closed, 4.0f);
  dl->AddPolyline(pts, 4, IM_COL32(255, 210, 80, 240), ImDrawFlags_Closed, 2.0f);
  dl->AddCircleFilled(pos, 2.0f, IM_COL32(255, 210, 80, 240));
}

} // namespace qt
