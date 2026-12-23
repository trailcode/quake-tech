# `render/camera` (`quake-tech-lib/include/render/camera.h`, `quake-tech-lib/src/camera.cpp`, lessons 02+)

One camera class for both navigation styles in the project's Z-up, right-handed world.

| Style  | Members                                                                                         |
| ------ | ----------------------------------------------------------------------------------------------- |
| FPV    | `update(dt, Camera_input)` (mouse look, WASD, arrows, Page Up/Down, End), `forward/right/up`    |
| Earth  | `orbit_around(pivot, dx, dy)`, `zoom_toward(pivot, factor)`, `pan_along_view(pivot, dx, dy, m)` |
| Shared | `view()`, `projection(aspect)` (`perspectiveRH_ZO`), `look_at(target)`                          |

`orbit_around` rotates the camera and its offset from the pivot by the same change, so an off-center pivot stays where it was on screen. Placing the camera at `pivot - forward * dist` would snap that pivot to the middle of the view on the first drag frame, which looked like the view jumping sideways after a click. `zoom_toward` only dollies along the pivot offset for the same reason.

Tests: `tests/camera_test.cpp`.
