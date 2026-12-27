# `ui/viewer_ui` (`quake-tech-lib/include/ui/viewer_ui.h`, `viewer_ui.inl`, `quake-tech-lib/src/viewer_ui.cpp`, lesson 02)

Shared input and ImGui chrome for tutorial viewers and the application. Lesson World bodies, the lesson 03 Split plane body, prefs field maps, annotation-color windows, and scene draw stay in `src/main.cpp` and each `tutNN.cpp`.

| Function / type                 | Purpose                                                                                     |
| ------------------------------- | ------------------------------------------------------------------------------------------- |
| `viewer_key_down`               | GLFW key is pressed                                                                         |
| `viewer_release_fpv_on_esc`     | Esc while FPV restores the free cursor                                                      |
| `viewer_read_camera_input`      | FPV mouse look / WASD, plus Doom / Quake arrows when ImGui is not typing                    |
| `viewer_draw_main_menu`         | File Save/Load (optional) and View toggles, including Split plane (03) and BSP tree options |
| `viewer_draw_camera_panel`      | Camera pose, Earth/FPV, fly speed, optional collide / lock help                             |
| `viewer_draw_render_panel`      | Culling, edges, headlamp, grid, optional SSAO, sky, clear color                             |
| `viewer_begin_world_window`     | World pane title and FPS line                                                               |
| `viewer_apply_earth_and_camera` | Earth nav, W/S zoom, then `camera.update`                                                   |

`Viewer_camera_panel` keeps lesson differences: fly-speed max, collide tooltip, lock disable, Aux help, and the L-lock line. Tutorials 02-13 and the application pass SSAO sliders into `viewer_draw_render_panel`.
