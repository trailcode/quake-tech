# `bsp/pick` (`quake-tech-lib/include/bsp/pick.h`, `quake-tech-lib/src/pick.cpp`; lesson 04 keeps `bsp_pick.*`)

Mouse picking against the solid node tree: a screen point becomes a ray, the ray finds the nearest face, and the face names the node that owns it. Lesson: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md); lessons 05 and 06 carry it unchanged. CPU-only (no ImGui, no WebGPU), so the tests in `tests/bsp_pick_test.cpp` (suite `BspPick`) run without a window.

## API

| Member                                    | Purpose                                                                                     |
| ----------------------------------------- | ------------------------------------------------------------------------------------------- |
| `bsp_screen_ray(view_proj, ndc_x, ndc_y)` | Ray through a screen point (`Bsp_pick_ray`: origin on the near plane, unit direction)       |
| `bsp_pick_polygon(tree, ray)`             | Nearest polygon hit from the front: `Bsp_pick { polygon, node, distance_m }`, -1 for a miss |

`ndc_x` and `ndc_y` are each in [-1, 1] with +y up. `view_proj` is the transform the scene is drawn with, and depth runs 0 to 1 (WebGPU), so the near point is `inverse(view_proj) * (x, y, 0, 1)` and the far point uses depth 1, each divided by `w`.

## Rules

- **Front faces only.** A polygon counts only when the ray runs against its normal. A face seen from behind is skipped, which matches back-face culling and the fact that solid space is never visible.
- **Plane, then polygon.** The ray's `t` on the polygon's plane is computed first. The hit is accepted when `t >= 0`, it is the nearest so far, and `polygon_contains_point` says the point is inside (or within the plane epsilon of an edge).
- **Owner.** The node whose `first_polygon` / `polygon_count` range holds the polygon index. The ranges tile `tree.polygons` (checked by `validate_bsp_node`).
- It tests the node tree's own (split) polygons. In lesson 06 the leaf view draws the leaf tree's pieces, which are cut differently, so the picked face can be a larger or smaller piece than the one drawn under it. The node it names is the node tree's.

## Used by

`src/main.cpp` / `tutNN.cpp`: when the mouse is free (not in fly mode) and ImGui does not want it (the cursor is not over a window), the cursor's NDC position becomes a ray, and the node found is passed to the tree window as `Bsp_tree_view_frame::picked_node`. [ui_bsp_tree.md](ui_bsp_tree.md) draws it as a magenta ring and a line of text. It is separate from the hover / pin highlight, so the two never fight. The same hit also feeds the 3D highlight: `face_overlay_mesh` and `face_outline_mesh` ([render_overlay.md](render_overlay.md)) for `tree.polygons[pick.polygon]`, with the outline width taken from `pick.distance_m`.

## Direction

Later lessons can use the same ray for leaf picking (which leaf holds the point where the ray lands) and for portal debugging.
