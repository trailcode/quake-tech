# 12 - CSG theory

**Outcome:** CSG boolean semantics (union, intersection, difference) captured as documented rules and test fixtures. Tutorial: [12-csg-theory.md](../../docs/tutorials/12-csg-theory.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 12 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 12-csg-theory.md
Goal:
- New folder tuts/12_csg_theory/:
  - Copy of tuts/11_culling_io_validation/ plus this phase
  - Add pvs_add_tutorial(12_csg_theory tut12_csg_theory ...)
  - Viewer is a flat floor and the CSG solid
  - tut12.cpp calls csg_union / csg_intersection / csg_difference
  - Do not draw the hub, BSP tree, portals, or PVS
- Brush concept:
  - Convex solid = intersection of half-spaces (Quake map primitive)
  - Liquids/clip/triggers/hints out of scope
- csg_bool:
  - Truth tables for union / intersection / difference on solid and empty
- csg_fixture:
  - Two overlapping box fixtures with expected results
  - Which fragments of A and B survive, which flip (difference)
  - Coplanar-face policy
  - Fixtures as test data in tests/, verified by an independent volume/area computation
- Short design note under src/doc/plans/ for the clipper API and the coplanar policy
- Optional 2D prototype of segment clipping against a solid tree
- Note why brushes fix doorway-shaped portals (solid wall volume) vs the thin lesson-02 walls

Out of scope: the 3D clipper implementation (phase 13).

Stop when native AND WASM Verify pass. Do not start phase 13. Do not git commit/push.
```

## Scope

| In                           | Out                |
| ---------------------------- | ------------------ |
| Rules, fixtures, design note | Production clipper |

## Verify

- [ ] Fixture tests pass natively; volumes match an independent computation
- [ ] tut12_csg_theory.exe calls the CSG operations on the first frame (breakpoints bind)
- [ ] WASM build/run shows the flat floor and the CSG solid

## Freeze

- Coplanar-face policy and the facing convention for flipped faces

## Handoff

Phase 13 implements brushes and the tree clipper against these fixtures.
