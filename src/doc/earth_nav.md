# `ui/earth_nav` (`quake-tech-lib/include/ui/earth_nav.h`, `earth_nav.inl`, `earth_pick.h`, `quake-tech-lib/src/earth_nav.cpp`, lesson 02)

Free-mouse Google Earth navigation for the main 3D view: LMB orbit around a depth-picked pivot, RMB pan, wheel / W/S zoom, double-click to enter FPV.

| Function / type                | Purpose                                                                                       |
| ------------------------------ | --------------------------------------------------------------------------------------------- |
| `Earth_nav_state`              | Orbit pivot and drag state                                                                    |
| `earth_nav_after_imgui`        | Run once per frame **after** all ImGui windows; respects `io.WantCaptureMouse` for that frame |
| `earth_nav_keyboard_zoom`      | W/S zoom in Earth mode (after ImGui, before `camera.update`)                                  |
| `earth_nav_draw_feedback`      | Orbit/pan glyphs; pivot diamond only during LMB orbit (hidden while RMB panning)              |
| `Earth_pivot_pick_fn`          | Lambda that maps screen coords to a world pivot                                               |
| `earth_mouse_ndc`              | Mouse pixels to NDC; false when the display size is empty                                     |
| `earth_pivot_from_hit`         | Hit: pivot along the ray; miss: keep the pivot under the cursor at the old distance           |
| `earth_pick_pivot_z_plane`     | Lesson 12 floor pick against `z = orbit_pivot.z`                                              |
| `earth_pick_pivot_z_plane_fn`  | Bind the floor pick into `Earth_pivot_pick_fn`                                                |
| `earth_pick_pivot_tree`        | Pivot from `bsp_pick_polygon` (`ui/earth_pick.h`; include after the lesson pick header)       |
| `earth_pick_pivot_tree_fn`     | Bind a tree pick into `Earth_pivot_pick_fn`; optional `geometry_ready` pointer                |
| `earth_pick_pivot_polygons`    | Pivot from `pick_polygon_list` (lesson 03)                                                    |
| `earth_pick_pivot_polygons_fn` | Bind a polygon-list pick into `Earth_pivot_pick_fn`                                           |
| `earth_pick_pivot_aux`         | Aux-pane pivot from `bsp_pick_polygon`; miss keeps the aux camera's old pivot                 |
| `earth_pick_pivot_aux_fn`      | Bind an aux-pane pick into the `View_aux::draw_gui` callback                                  |
| `viewer_hover_pick`            | Free-mouse face pick for the main view and BSP tree window                                    |

`io.WantCaptureMouse` at `NewFrame` reflects the **previous** frame. Routing Earth input before the windows are built makes the 3D view ignore clicks whenever a panel had focus last frame, which breaks orbit and pivot pick.

Pivot pick uses the same ray as lesson 04 (`bsp_screen_ray`). Lesson 02 still builds that ray and `pick_polygon_list` locally, then shares `earth_mouse_ndc` and `earth_pivot_from_hit`. Lesson 03 binds `earth_pick_pivot_polygons_fn`. Lessons 04-11, 13, and the application bind `earth_pick_pivot_tree_fn`; the application passes `&node_tree_ready` so an unbuilt node oracle uses the miss fallback. Lesson 12 binds `earth_pick_pivot_z_plane_fn`. Aux panes bind `earth_pick_pivot_aux_fn`. A miss keeps the pivot under the cursor at the prior distance so clicking the sky does not yank the view. `earth_pick.h` is included after the lesson's pick header so lesson 04 can keep its local `Bsp_pick_ray` while later lessons use `qt::`.

Wheel and W/S zoom depth-pick under the **current mouse** each frame (then update `orbit_pivot`) so dolly runs toward the cursor, not a stale pivot.