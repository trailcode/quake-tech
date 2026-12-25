#pragma once

// Cursor glyphs for free-mouse (Earth) navigation. While a drag is active the OS cursor is hidden and a glyph is
// drawn in the ImGui foreground list: an orbit ring for left-drag, a four-arrow cross for right-drag pan.

#include "imgui.h"

namespace qt
{

enum class Nav_cursor_kind
{
  None,
  Orbit,
  Pan,
};

// Hides the OS cursor for this frame and draws the glyph at `pos` (screen pixels). None does nothing.
void draw_nav_cursor(Nav_cursor_kind kind, const ImVec2& pos);

// A small diamond with a dot where the orbit pivot lands on screen.
void draw_pivot_marker(const ImVec2& pos);

} // namespace qt
