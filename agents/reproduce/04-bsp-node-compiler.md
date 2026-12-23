# 04 - BSP node compiler

**Outcome:** Solid node BSP tree compiled from the test world; painter's-order draw; solid/empty and line-of-sight queries. Tutorial: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 04 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 04-bsp-node-compiler.md
- tutorials/03_bsp_node_theory/geom/plane.h, src/doc/architecture.md

Goal:
- New folder tutorials/04_bsp_node_compiler/ = copy of tutorials/03_bsp_node_theory/ plus this phase; add pvs_add_tutorial(04_bsp_node_compiler tut04_bsp_node_compiler ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in its tests/ folder -> tut04_bsp_node_compiler_tests. Keep the cross-phase UX (fly camera, arrows, crosshair, headlamp, grid)
- bsp_compile_node: recursive build; flat arrays with indices (nodes, planes, polygons in pre-order); sentinels c_child_solid / c_child_empty (back is solid, front is empty when a list runs out)
- Greedy splitter chooser: score = splits + balance_weight * |front - back| (a cut polygon counts on both sides), lowest wins, ties to the first; weight is a Bsp_options parameter; classification only while scoring
- On the splitter plane: same-facing polygons stay in the node, opposite-facing go to the back list
- Recursion depth guard (assert) for debug builds; WASM stacks are small
- validate_bsp: indices in range, every node reachable exactly once, every polygon owned once / on its plane / facing its way, stats consistent
- bsp_query: classify_point_solid (on the plane counts as front), line_of_sight_clear (blocked by solid space OR by crossing a node plane inside one of that node's polygons: the world's walls have no thickness), bsp_back_to_front(eye)
- geom/plane: reuse the lesson 03 plane from quake-tech-lib (`#include <geom/plane.h> // lesson 03`); polygon_contains_point already lives there
- Renderer: Draw_options::depth_test (extra pipelines: depth compare Always, no depth writes)
- World: add two thin double-sided walls crossing in an X in room B (20 polygons, 40 triangles), so splits are unavoidable
- Viewer: stats (nodes, depth, splits, polygons before/after, terminators), balance weight slider (rebuild), BSP draw order toggle, depth test toggle (mesh re-uploaded only when the order changes), camera collision (axis-by-axis slide of the standing player box: 5 ft 9 in tall, 0.25 m XY, 0.11 m up, 1.64 m down; a step is dropped when the box would overlap solid), "camera is in solid/empty" readout, draggable line-of-sight target (default (9, 3, 1.5))
- bsp_query viewer helpers: bsp_find_path (nodes visited + went_back per step, returns the terminator; agrees with classify_point_solid), bsp_polygon_owners, bsp_subtree_nodes, bsp_nodes_in_view(view_proj, eye) (eye strictly in front of the node plane AND a polygon not entirely outside one frustum plane; WebGPU z 0..1; no occlusion)
- bsp_layout (pure, no ImGui): compute_bsp_layout: each terminator takes the next slot left to right (front subtree left of back), a node sits over the midpoint of its children, row = depth - 1, terminators one row below their parent
- ui_bsp_tree: ImGui window "BSP tree" (View menu): draw list diagram on a transparent child canvas (`InvisibleButton` + `IsItemHovered(RectOnly)` or parent-hierarchy `IsWindowHovered(RootWindow|ChildWindows)` clipped to the child rect, because HoveredWindow often stays on the parent over the empty child), zoom slider, camera path in orange, green nodes = in view, E/S terminator squares, tooltip with plane / counts / camera side; hover = highlight node, click pins (toggle), Unpin button; returns the highlight node (hover, else pin, else -1). `main.cpp` lights that node's faces as Face/Outline overlays (not only mesh tint), so the leaf view still shows the highlight.
- Viewer: highlight tints the node's polygons yellow (mix 0.85) and its subtree's faint cyan (mix 0.45) in the uploaded mesh, only in BSP order (the tree's split polygons); re-upload only when the order or the highlight changes; the pin resets when the tree is rebuilt
- bsp_pick (pure, no ImGui): bsp_screen_ray(view_proj, ndc_x, ndc_y) (unproject depth 0 and 1; WebGPU z 0..1) and bsp_pick_polygon(tree, ray) -> { polygon, node, distance_m } (nearest polygon hit from the front only, i.e. the ray runs against the normal; inside test via polygon_contains_point; owner from the per-node polygon ranges; -1 for a miss)
- render_overlay (pure, no WebGPU): polygon_bounds, plane_overlay_mesh (a square on the plane clipped to the level's box with split_polygon, counterclockwise from the front; non-zero lift emits +/- copies along the normal), overlay_lifted_polygons, face_overlay_mesh (the polygon lifted along its normal), face_outline_mesh (a band just inside each edge, mitered corners, width capped at a quarter of the inradius, repeated vertices ignored), outline_width_m (proportional to distance, with a floor and a ceiling)
- Renderer: Overlay_slot {Plane, Face, Outline}; set_overlay(slot, mesh); draw_overlays(pass, view_proj, camera_pos, options) after draw in the same pass with the same uniform inputs. Plane and Face use a blended pipeline (alpha 0.35, depth tested, no depth writes, unlit); Outline is opaque and unlit
- Viewer: with the mouse free and not over an ImGui window, the face under the cursor gets a pink translucent fill plus a white outline (lifted 1 cm, outline width from the hit distance in 2 mm steps) and its node is ringed magenta in the tree window (Bsp_tree_view_frame::picked_node, separate from the hover / pin highlight); the hovered or pinned node's plane is a yellow translucent quad lifted 1 cm both ways; overlays are rebuilt only when the face, the width, or the node changes
- Tests: bsp_layout (empty, single polygon, test world consistency), bsp_query_view (path vs classify, owners, subtree flags, nodes in view), score, empty and single-polygon trees, coplanar same/opposite facing, split counts and area conservation, validate_bsp on the test world for several weights, random polygon soup, point classification vs a box oracle, line of sight vs an oracle (doorway + X walls) and symmetric, back-to-front is a permutation, draw order vs random ray casts, bsp_pick (center ray equals the camera forward, edges turn the right way, every face picked from in front, not from behind, a miss, owner matches bsp_polygon_owners), render_overlay (plane quad on its plane inside the box and facing its normal, empty when it misses, every node plane non-empty, lift clears both sides, overlay_lifted_polygons identity/both-sides; outline inside its polygon, requested width, facing the normal, capped on a small face, repeated vertex, every tree polygon)
- Docs: lesson 04, src/doc/bsp_compile_node.md, bsp_query.md, bsp_layout.md, ui_bsp_tree.md, bsp_pick.md, render_overlay.md, renderer.md, architecture.md rows, README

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
- [ ] Collision stops the camera at walls, floor, ceiling, and the X walls, lets it through the doorway, and slides along walls
- [ ] Stats match between native and WASM for the same input
- [ ] BSP tree window: hovering a node tints its polygons in 3D (pin keeps it) and draws its plane as a yellow translucent quad; the camera path ends in the terminator the "camera is in" readout names
- [ ] Viewer: with the mouse free (Esc) and not over a window, the face under the cursor gets a pink fill and a white outline and its node gets a magenta ring in the tree window (native and WASM); over a window or while captured there is no pick, and hovering a tree node still works at the same time; `BspPick` and `RenderOverlay` tests pass

## Freeze

- Node storage (flat arrays, indices, solid and empty sentinels, pre-order, per-node polygon ranges)
- The on-plane rule (same facing in the node, opposite facing behind)
- The node tree stays as a comparison oracle for later phases

## Handoff

Phase 05 documents leaf types and builds the PVS RLE codec.
