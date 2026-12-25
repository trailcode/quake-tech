# `ui/nav_cursor` (`quake-tech-lib/include/ui/nav_cursor.h`, `quake-tech-lib/src/nav_cursor.cpp`, lessons 02+)

Feedback for free-mouse (Earth) navigation. `main.cpp` calls it once per frame, after the ImGui windows and before the crosshair. Mouse routing and pivot pick live in [earth_nav.md](earth_nav.md) and must run in that same window (after ImGui), not at the start of the frame.

| Function                     | Purpose                                                                                                   |
| ---------------------------- | --------------------------------------------------------------------------------------------------------- |
| `draw_nav_cursor(kind, pos)` | Hides the OS cursor (`ImGuiMouseCursor_None`) and draws an orbit ring (LMB) or a pan cross (RMB) at `pos` |
| `draw_pivot_marker(pos)`     | Yellow diamond and dot where the orbit pivot projects on screen                                           |

Glyphs go on the ImGui foreground draw list with a dark underlay so they read on the sky and on bright walls. They show only while the button is down and the mouse is not captured (FPV).

The pivot itself comes from the CPU ray pick (`bsp_pick_polygon`) at the press; a miss keeps the pivot under the cursor at the previous pivot distance, so clicking the sky does not swing the view.
