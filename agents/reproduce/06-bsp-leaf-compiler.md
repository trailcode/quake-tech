# 06 - BSP leaf compiler

**Outcome:** Solid leaf-tree types and the PVS zero-run-length codec defined; solid leaf tree compiled from polygons, queried, and drawn per leaf with WebGPU. Tutorial: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 06 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 06-bsp-leaf-compiler.md
- src/doc/plans/bsp-pipeline.md (node storage, memory strategy)
- src/doc/bsp_compile_node.md, src/doc/bsp_leaf_tree.md, src/doc/architecture.md

Goal:
- New folder tuts/06_bsp_leaf_compiler/ = copy of tuts/05_player_collision/ plus this phase; add pvs_add_tutorial(06_bsp_leaf_compiler tut06_bsp_leaf_compiler ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in its tests/ folder -> tut06_bsp_leaf_compiler_tests. Drop any test file that is unchanged from an earlier lesson. Drop local bsp_layout_2d.*, bsp_query.*, ui_bsp_tree.*, and view_collide.* and include `<ui/bsp_layout_2d.h>`, `<bsp/query.h> // lesson 05`, `<ui/bsp_tree.h>`, and `<view/view_collide.h> // lesson 05`. Keep the cross-phase UX (fly camera, arrows, crosshair, headlamp, grid)
- bsp_leaf_tree.h/.cpp:
  - Plane-only node (Bsp_leaf_node, named apart from Bsp_node)
  - Child link tagged node | leaf | solid (Bsp_child with a kind; traversal checks the kind before moving)
  - Leaf (polygon range, bounds, PVS row, c_no_pvs_row until a PVS exists)
  - Bsp_leaf_tree
  - bsp_leaf_set_bounds
  - Bsp_leaf_stats filled by the compiler
- pvs_encode_rle:
  - Pack one bit per leaf (LSB first)
  - Encode / decode with zero-run-length (a zero byte is always 0x00 + count 1-255; longer runs split into several markers)
  - Decode refuses corrupt input by returning false
- Document the array growth strategy in src/doc/plans/bsp-pipeline.md (pre-counting is impossible before splits, so the rule is reserve-then-grow with no per-node allocation)
- bsp_compile_leaf:
  - Each splitter is an unused polygon, and every same-facing polygon on its plane is consumed by the same node
  - Nodes store only planes
  - "used as splitter" flag inherited by split pieces
  - On-plane polygons sorted by normal direction
  - Leaf when all front-list polygons are used
  - Leaves only on the front; back is a node or solid
- Splitter selection ignores used polygons
- bsp_query_leaf:
  - Check before you move
  - Point location
  - Line of sight on the leaf tree
- render_world v1:
  - One GPU vertex/index range per leaf
  - Draw all leaves with back-face culling + depth
- Debug view coloring each leaf
- Viewer:
  - Leaf view on by default, Color by leaf, lock render set (L)
  - Collision and leaf line of sight use the leaf tree
  - Lesson 04 overlays (hovered node plane quad, picked face fill and outline, magenta ring in the tree window) keep working in the leaf view
  - No new overlay code is needed because they are drawn after the scene
- Tests:
  - RLE round trip, all zeros, all ones, alternating bytes
  - Runs longer than the marker width (255 / 256 / 1000)
  - Sparse row, random fuzz at several densities
  - Corrupt-input rejection and random garbage
  - Leaf bounds and child kinds
  - Leaf convexity
  - Solid/empty agreement with the node tree for random points
  - No used splitter reselected
  - Line of sight
- Module docs updated

Out of scope: portals, PVS, culling.

Stop when native AND WASM Verify pass. Do not start phase 07. Do not git commit/push.
```

## Scope

| In                                                           | Out          |
| ------------------------------------------------------------ | ------------ |
| Leaf types, RLE codec, leaf compiler, queries, per-leaf draw | Portals, PVS |

## Verify

- [ ] `Pvs` RLE tests pass (round trip and adversarial inputs); `BspLeafTree` tests pass
- [ ] `BspLeaf`, `BspLeafQuery`, and `RenderWorld` tests pass natively (`tut06_bsp_leaf_compiler_tests`)
- [ ] Stats on the test world at balance weight 0.5: 5 leaves; node count within one of lesson 04's (19 against 18); the split count is recorded and higher (14 against 2) because convex leaves need whole wall pieces
- [ ] Viewer: the leaf view draws the test world; "Color by leaf" gives one color per leaf; collision stops at walls (native and WASM)
- [ ] Viewer: in the leaf view, hovering a node in the BSP tree window draws its plane as a translucent quad, and with the mouse free the face under the cursor gets a pink fill, a white outline, and its node ring (native and WASM)
- [ ] Arrow keys fly and turn without mouse capture; the crosshair shows while captured
- [ ] WASM build runs with the same leaf view as native
- [ ] ASCII check and gutter check report no hits in `src/` and `tuts/`

## Freeze

- Child encoding (`Bsp_child`: kind node | leaf | solid, plus an index for node and leaf) and the RLE byte format (`pvs_encode_rle.h` header comment; phase 11 writes it to disk unchanged)
- `Bsp_leaf_tree` array layout (planes, nodes, leaves, polygons grouped per leaf) and the per-leaf index ranges from `leaf_index_ranges` (used by culling and save/load)
- `validate_bsp_leaf` rules: leaves hang only off fronts, every leaf polygon is used and owned by one leaf, every leaf is convex

## Handoff

Phase 07 finds the camera leaf, draws via a PVS container, and creates initial portals.
