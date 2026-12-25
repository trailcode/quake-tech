# 05 - BSP leaf theory

**Outcome:** Leaf and solid-leaf data structures defined; PVS zero-run-length codec implemented and tested. Tutorial: [05-bsp-leaf-theory.md](../../docs/tutorials/05-bsp-leaf-theory.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 05 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 05-bsp-leaf-theory.md
- src/doc/plans/bsp-pipeline.md (node storage, memory strategy)

Goal:
- New folder tuts/05_bsp_leaf_theory/ = copy of tuts/04_bsp_node_compiler/ plus this phase; add pvs_add_tutorial(05_bsp_leaf_theory tut05_bsp_leaf_theory ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in its tests/ folder -> tut05_bsp_leaf_theory_tests. Drop any test file that is unchanged from an earlier lesson. Drop local bsp_layout_2d.*, bsp_query.*, and ui_bsp_tree.* and include `<ui/bsp_layout_2d.h>`, `<bsp/query.h>`, and `<ui/bsp_tree.h>` with `// lesson 04`. Keep the cross-phase UX (fly camera, arrows, crosshair, headlamp, grid)
- bsp_leaf_tree.h/.cpp:
  - Plane-only node (Bsp_leaf_node, named apart from Bsp_node)
  - Child link tagged node | leaf | solid (Bsp_child with a kind; traversal checks the kind before moving)
  - Leaf (polygon range, bounds, PVS row, c_no_pvs_row until a PVS exists)
  - Bsp_leaf_tree
  - bsp_leaf_set_bounds
- pvs_encode_rle:
  - Pack one bit per leaf (LSB first)
  - Encode / decode with zero-run-length (a zero byte is always 0x00 + count 1-255; longer runs split into several markers)
  - Decode refuses corrupt input by returning false
- Document the array growth strategy in src/doc/plans/bsp-pipeline.md (pre-counting is impossible before splits, so the rule is reserve-then-grow with no per-node allocation)
- Tests:
  - Round trip, all zeros, all ones, alternating bytes
  - Runs longer than the marker width (255 / 256 / 1000)
  - Sparse row, random fuzz at several densities
  - Corrupt-input rejection and random garbage
  - Leaf bounds and child kinds

Out of scope: the compiler itself (phase 06), portals.

Stop when native AND WASM Verify pass. Do not start phase 06. Do not git commit/push.
```

## Scope

| In                                      | Out      |
| --------------------------------------- | -------- |
| Leaf-tree types, RLE codec, plan update | Compiler |

## Verify

- [ ] `Pvs` RLE tests pass (round trip and adversarial inputs); `BspLeafTree` tests pass
- [ ] Both targets build; viewer unchanged (the lesson 04 picked-face highlight, outline, and plane quad still work; this snapshot's updated `BspPick` and `RenderOverlay` tests pass)
- [ ] Arrow keys fly and turn without mouse capture; the crosshair shows while captured

## Freeze

- Child encoding (`Bsp_child`: kind node | leaf | solid, plus an index for node and leaf) and the RLE byte format (`pvs_encode_rle.h` header comment; phase 11 writes it to disk unchanged)

## Handoff

Phase 06 implements the solid leaf compiler using these types.
