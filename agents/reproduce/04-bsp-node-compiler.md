# 04 - BSP node compiler

**Outcome:** Solid node BSP tree compiled from the test world; painter's-order draw; solid/empty and line-of-sight queries. Tutorial: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 04 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 04-bsp-node-compiler.md
- tuts/03_bsp_node_theory/geom/plane.h, src/doc/architecture.md

Goal:
- New folder tuts/04_bsp_node_compiler/ = copy of tuts/03_bsp_node_theory/ plus this phase; add pvs_add_tutorial(04_bsp_node_compiler tut04_bsp_node_compiler ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in its tests/ folder -> tut04_bsp_node_compiler_tests. Drop any test file that is unchanged from an earlier lesson. Keep the cross-phase UX (fly camera, arrows, crosshair, headlamp, grid)
- bsp_compile_node:
  - Recursive build
  - Flat arrays with indices (nodes, planes, polygons in pre-order)
  - Sentinels c_child_solid / c_child_empty (back is solid, front is empty when a list runs out)
- Greedy splitter chooser:
  - score = splits + balance_weight * |front - back| (a cut polygon counts on both sides)
  - Lowest wins, ties to the first
  - Weight is a Bsp_options parameter
  - Classification only while scoring
- On the splitter plane:
  - Same-facing polygons stay in the node
  - Opposite-facing go to the back list
- Recursion depth guard (assert) for debug builds; WASM stacks are small
- validate_bsp:
  - Indices in range
  - Every node reachable exactly once
  - Every polygon owned once / on its plane / facing its way
  - Stats consistent
- bsp_query:
  - classify_point_solid (on the plane counts as front)
  - line_of_sight_clear (blocked by solid space OR by crossing a node plane inside one of that node's polygons: the world's walls have no thickness)
  - bsp_back_to_front(eye)
- geom/plane:
  - Reuse the lesson 03 plane from quake-tech-lib (`#include <geom/plane.h> // lesson 03`)
  - polygon_contains_point already lives there
- Renderer:
  - Draw_options::depth_test (extra pipelines: depth compare Always, no depth writes)
  - write_ssao_depth when SSAO is on and painter's order left depth empty
- World:
  - Add two thin double-sided walls crossing in an X in room B (20 polygons, 40 triangles), so splits are unavoidable
- Viewer:
  - Stats (nodes, depth, splits, polygons before/after, terminators)
  - Balance weight slider (rebuild)
  - BSP draw order toggle
  - Depth test toggle (mesh re-uploaded only when the order changes)
  - Camera collision (axis-by-axis slide of the standing player box: 5 ft 9 in tall, 0.25 m XY, 0.11 m up, 1.64 m down; a step is dropped when the box would overlap solid; FPV entry lifts or shifts the box out if Earth left it overlapping)
  - "camera is in solid/empty" readout
  - Draggable line-of-sight target (default (9, 3, 1.5))
- bsp_query viewer helpers:
  - bsp_find_path (nodes visited + went_back per step, returns the terminator; agrees with classify_point_solid)
  - bsp_polygon_owners
  - bsp_subtree_nodes
  - bsp_nodes_in_view(view_proj, eye) (eye strictly in front of the node plane AND a polygon not entirely outside one frustum plane; WebGPU z 0..1; no occlusion)
- bsp_layout_2d (pure, no ImGui):
  - compute_bsp_layout: each terminator takes the next slot left to right (front subtree left of back)
  - A node sits over the midpoint of its children
  - row = depth - 1, terminators one row below their parent
- ui_bsp_tree:
  - ImGui window "BSP tree" (View menu)
  - ImGui window "BSP tree options" (View menu): Zoom, Compact (default 0.75), Rotate CCW (default on), Unpin, Solid S annotate
  - Draw list diagram on a transparent child canvas (InvisibleButton + IsItemHovered(RectOnly) or parent-hierarchy IsWindowHovered(RootWindow|ChildWindows) clipped to the child rect)
  - Default view is Rotate CCW: root on the left, front children down, back children up; camera path in orange, green nodes = in view, E/S terminator squares
  - Tooltip with plane / counts / camera side
  - Hover = highlight node, click pins (toggle), Unpin button
  - Returns the highlight node (hover, else pin, else -1)
  - tut04.cpp lights that node's faces as Face/Outline overlays (not only mesh tint), so the leaf view still shows the highlight
- Viewer highlight:
  - Tints the node's polygons yellow (mix 0.85) and its subtree's faint cyan (mix 0.45) in the uploaded mesh, only in BSP order
  - Re-upload only when the order or the highlight changes
  - The pin resets when the tree is rebuilt
- bsp_pick (pure, no ImGui):
  - bsp_screen_ray(view_proj, ndc_x, ndc_y) (unproject depth 0 and 1; WebGPU z 0..1)
  - bsp_pick_polygon(tree, ray) -> { polygon, node, distance_m } (nearest polygon hit from the front only; inside test via polygon_contains_point; owner from the per-node polygon ranges; -1 for a miss)
- render_overlay (pure, no WebGPU):
  - polygon_bounds
  - plane_overlay_mesh (square on the plane clipped to the level's box with split_polygon; non-zero lift emits +/- copies along the normal)
  - overlay_lifted_polygons
  - face_overlay_mesh (polygon lifted along its normal)
  - face_outline_mesh (screen-space wire quads, repeated vertices ignored)
  - outline_width_m (legacy world width; the wire shader uses a fixed pixel stroke)
- Renderer overlays:
  - Overlay_slot {Plane, Face, Outline}
  - set_overlay(slot, mesh)
  - draw_overlays(pass, view_proj, camera_pos, options) after draw in the same pass with the same uniform inputs
  - Plane and Face: blended pipeline (alpha 0.35, depth tested, no depth writes, unlit)
  - Outline: screen-space wire shader, about 3 px
- Viewer pick overlays:
  - With the mouse free and not over an ImGui window, the face under the cursor gets a pink translucent fill plus a white outline (lifted 1 cm, outline width from the hit distance in 2 mm steps)
  - Its node is ringed magenta in the tree window (Bsp_tree_view_frame::picked_node, separate from the hover / pin highlight)
  - The hovered or pinned node's plane is a yellow translucent quad lifted 1 cm both ways
  - Overlays are rebuilt only when the face, the width, or the node changes
- Tests:
  - bsp_layout_2d (empty, single polygon, test world consistency)
  - bsp_query_view (path vs classify, owners, subtree flags, nodes in view)
  - Score, empty and single-polygon trees, coplanar same/opposite facing
  - Split counts and area conservation
  - validate_bsp on the test world for several weights, random polygon soup
  - Point classification vs a box oracle
  - Line of sight vs an oracle (doorway + X walls) and symmetric
  - Back-to-front is a permutation, draw order vs random ray casts
  - bsp_pick (center ray equals the camera forward, every face picked from in front, not from behind, a miss, owner matches bsp_polygon_owners)
  - render_overlay (plane quad on its plane inside the box, lift clears both sides, outline inside its polygon, requested width, repeated vertex)
- Docs:
  - Lesson 04
  - src/doc/bsp_compile_node.md, bsp_query.md, bsp_layout_2d.md, ui_bsp_tree.md, bsp_pick.md, render_overlay.md, renderer.md
  - architecture.md rows, README

Out of scope: leaf trees, portals.

Stop when native AND WASM Verify pass. Do not start phase 05. Do not git commit/push.
```

## Scope

| In                                     | Out           |
| -------------------------------------- | ------------- |
| Node compiler, queries, painter's draw | Leaf compiler |
| Splitter scoring, X-wall test geometry | PVS           |
| Collision probe in the viewer          | Physics       |

## Verify

- [ ] `tut04_bsp_node_compiler_tests` passes (invariants, solid/empty, line of sight, draw order)
- [ ] The compile reports at least 2 splits for the test world at every balance weight; weight 0 gives the fewest nodes; the panel stats equal the unit-test stats
- [ ] Painter's order draw looks correct with the depth test off (native + WASM); with the BSP order off it breaks from room A
- [ ] Collision stops the camera at walls, floor, ceiling, and the X walls, lets it through the doorway, and slides along walls. Entering FPV from an Earth pose whose standing box overlaps solid still leaves WASD able to move
- [ ] Stats match between native and WASM for the same input
- [ ] BSP tree window: hovering a node tints its polygons in 3D (pin keeps it) and draws its plane as a yellow translucent quad; the camera path ends in the terminator the "camera is in" readout names
- [ ] Viewer: with the mouse free (Esc) and not over a window, the face under the cursor gets a pink fill and a white outline and its node gets a magenta ring in the tree window (native and WASM); over a window or while captured there is no pick, and hovering a tree node still works at the same time; `BspPick` and `RenderOverlay` tests pass

## Freeze

- Node storage (flat arrays, indices, solid and empty sentinels, pre-order, per-node polygon ranges)
- The on-plane rule (same facing in the node, opposite facing behind)
- The node tree stays as a comparison oracle for later phases

## Handoff

Phase 05 defines leaf types and the PVS RLE codec, compiles the solid leaf tree, and draws it leaf by leaf.
