# `ui/viewer_ui` (`quake-tech-lib/include/ui/viewer_ui.h`, `viewer_ui.inl`, `quake-tech-lib/src/viewer_ui.cpp`, lesson 02)

Shared input and ImGui chrome for tutorial viewers and the application. Node BSP, Leaf BSP, and CSG widgets live in `ui/viewer_world` so the lessons fill a frame instead of copying the ImGui body. The lesson 03 Split plane body, prefs field maps, annotation-color windows, and scene draw stay in `src/main.cpp` and each `tutNN.cpp`.

| Function / type                 | Purpose                                                                                          |
| ------------------------------- | ------------------------------------------------------------------------------------------------ |
| `viewer_key_down`               | GLFW key is pressed                                                                              |
| `viewer_release_fpv_on_esc`     | Esc while FPV restores the free cursor                                                           |
| `viewer_read_camera_input`      | FPV mouse look / WASD, plus Doom / Quake arrows when ImGui is not typing                         |
| `viewer_draw_main_menu`         | File Save/Load (optional) and View toggles, including Node BSP, Leaf BSP, CSG, and Portals & PVS |
| `viewer_draw_camera_panel`      | Camera pose, Earth/FPV, fly speed, optional collide / lock help                                  |
| `viewer_draw_render_panel`      | Culling, edges, headlamp, grid, optional SSAO, sky; clear color only when space sky is off       |
| `viewer_begin_world_window`     | World pane title and FPS line; pass a taller height when save/load is shown                      |
| `viewer_apply_earth_and_camera` | Earth nav, W/S zoom, then `camera.update`                                                        |

`Viewer_camera_panel` keeps lesson differences: fly-speed max, collide tooltip, lock disable, Aux help, and the L-lock line. Tutorials 02-13 and the application pass SSAO sliders into `viewer_draw_render_panel`.

## `ui/viewer_world` (`quake-tech-lib/include/ui/viewer_world.h`, `quake-tech-lib/src/viewer_world.cpp`)

Shared World leftovers and the compiler panes. Each lesson fills a frame (stats, bool pointers, rebuild callbacks) and calls the window helper.

| Function / type                    | Purpose                                                                                          |
| ---------------------------------- | ------------------------------------------------------------------------------------------------ |
| `viewer_world_mesh_counts`         | Polygon and triangle counts in **World**                                                         |
| `viewer_world_leaf_or_node_counts` | Leaf or node mesh counts, depending on the leaf view                                             |
| `viewer_draw_world_file`           | Path, Save, Load, status, and sealed/legal line (lesson 11+)                                     |
| `viewer_node_bsp_window`           | Balance weight, node stats, painter's order, depth test, camera solid/empty; app lazy oracle/LOS |
| `viewer_leaf_bsp_window`           | Leaf draw toggles, leaf stats, camera leaf; lesson 06 lock; app leaf LOS                         |
| `viewer_begin_csg_window`          | **CSG** pane chrome (lessons 12-13 and the app); 13/app place it below the BSP tree              |
| `viewer_draw_csg_compile_stats`    | Brush/clip/compile timings and sealed status (lesson 13 and the app)                             |
