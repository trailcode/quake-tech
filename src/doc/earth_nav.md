# `ui/earth_nav` (`quake-tech-lib/include/ui/earth_nav.h`, `earth_nav.inl`, `quake-tech-lib/src/earth_nav.cpp`, lesson 02)

Free-mouse Google Earth navigation for the main 3D view: LMB orbit around a depth-picked pivot, RMB pan, wheel / W/S zoom, double-click to enter FPV.

| Function / type              | Purpose                                                                                           |
| ---------------------------- | ------------------------------------------------------------------------------------------------- |
| `Earth_nav_state`            | Orbit pivot and drag state                                                                        |
| `earth_nav_after_imgui`      | Run once per frame **after** all ImGui windows; respects `io.WantCaptureMouse` for that frame   |
| `earth_nav_keyboard_zoom`    | W/S zoom in Earth mode (after ImGui, before `camera.update`)                                      |
| `earth_nav_draw_feedback`    | Orbit/pan glyphs; pivot diamond only during LMB orbit (hidden while RMB panning)                  |
| `Earth_pivot_pick_fn`        | Lambda that maps screen coords to a world pivot (usually `bsp_pick_polygon` or `pick_polygon_list`) |

`io.WantCaptureMouse` at `NewFrame` reflects the **previous** frame. Routing Earth input before the windows are built makes the 3D view ignore clicks whenever a panel had focus last frame, which breaks orbit and pivot pick.

Pivot pick uses the same ray as lesson 04 (`bsp_screen_ray`). Lessons 02-03 call `pick_polygon_list` on the drawn polygons; later lessons use `bsp_pick_polygon`. A miss keeps the pivot under the cursor at the prior distance so clicking the sky does not yank the view.

Wheel and W/S zoom depth-pick under the **current mouse** each frame (then update `orbit_pivot`) so dolly runs toward the cursor, not a stale pivot.