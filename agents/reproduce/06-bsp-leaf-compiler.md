# 06 - BSP leaf compiler

**Outcome:** Solid leaf tree compiled from polygons, queried, and drawn per leaf with WebGPU. Tutorial: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 06 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 06-bsp-leaf-compiler.md
- src/doc/bsp_compile_node.md, src/doc/bsp_leaf_tree.md, src/doc/architecture.md

Goal:
- bsp_compile_leaf:
  - Each splitter is an unused polygon, and every same-facing polygon on its plane is consumed by the same node
  - Nodes store only planes
  - "used as splitter" flag inherited by split pieces
  - On-plane polygons sorted by normal direction
  - Leaf when all front-list polygons are used
  - Leaves only on the front; back is a node or solid
- Splitter selection ignores used polygons
- bsp_query updated:
  - Check before you move
  - Point location
  - Line of sight on the leaf tree
- render_world v1:
  - One GPU vertex/index range per leaf
  - Draw all leaves with back-face culling + depth
- Debug view coloring each leaf
- Viewer:
  - Lesson 04 overlays (hovered node plane quad, picked face fill and outline, magenta ring in the tree window) keep working in the leaf view
  - No new code is needed because they are drawn after the scene
- Tests:
  - Leaf convexity
  - Solid/empty agreement with the node tree for random points
  - No used splitter reselected
  - Line of sight
- Module docs updated

Out of scope: portals, PVS, culling.

Stop when native AND WASM Verify pass. Do not start phase 07. Do not git commit/push.
```

## Scope

| In                                    | Out          |
| ------------------------------------- | ------------ |
| Leaf compiler, queries, per-leaf draw | Portals, PVS |

## Verify

- [ ] `BspLeaf`, `BspLeafQuery`, and `RenderWorld` tests pass natively (`tut06_bsp_leaf_compiler_tests`)
- [ ] Stats on the test world at balance weight 0.5: 5 leaves; node count within one of lesson 04's (19 against 18); the split count is recorded and higher (14 against 2) because convex leaves need whole wall pieces
- [ ] Viewer: the leaf view draws the test world; "Color by leaf" gives one color per leaf; collision stops at walls (native and WASM)
- [ ] Viewer: in the leaf view, hovering a node in the BSP tree window draws its plane as a translucent quad, and with the mouse free the face under the cursor gets a pink fill, a white outline, and its node ring (native and WASM); the inherited `BspPick` and `RenderOverlay` tests pass
- [ ] Arrow keys fly and turn without mouse capture; the crosshair shows while captured
- [ ] WASM build runs with the same leaf view as native
- [ ] ASCII check and gutter check report no hits in `src/` and `tuts/`

## Freeze

- `Bsp_leaf_tree` array layout (planes, nodes, leaves, polygons grouped per leaf) and the per-leaf index ranges from `leaf_index_ranges` (used by culling and save/load)
- `validate_bsp_leaf` rules: leaves hang only off fronts, every leaf polygon is used and owned by one leaf, every leaf is convex

## Handoff

Phase 07 finds the camera leaf, draws via a PVS container, and creates initial portals.
