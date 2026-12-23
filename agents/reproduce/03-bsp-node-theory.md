# 03 - BSP node theory

**Outcome:** Plane, point/polygon classification with a single epsilon policy, and polygon splitting, fully tested. Tutorial: [03-bsp-node-theory.md](../../docs/tutorials/03-bsp-node-theory.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 03 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 03-bsp-node-theory.md
- src/doc/architecture.md, src/doc/geom_polygon.md

Goal:
- New folder tutorials/03_bsp_node_theory/ = copy of tutorials/02_camera_polygons/ plus this phase; add pvs_add_tutorial(03_bsp_node_theory tut03_bsp_node_theory ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in its tests/ folder -> tut03_bsp_node_theory_tests
- geom/polygon, geom/mesh, render/sky, render/camera, and ui/nav_cursor: reuse the lesson 02 modules from quake-tech-lib (`#include <geom/polygon.h> // lesson 02`, `#include <ui/nav_cursor.h> // lesson 02`); do not keep local copies
- geom/plane: Plane, signed distance, classify_point (front / back / on) with one central epsilon, and polygon_contains_point (unused in this lesson; later tutorials use it)
- classify_polygon: front / back / on / spanning
- split_polygon: front and back pieces; new vertices on the plane; interpolate per-vertex data when it exists (polygons carry one flat color today, so copy it); preserve winding and the "used as splitter" flag copy hook
- partition_polygons: front / back / on lists, spanning polygons split; reports split_count
- Keep the cross-phase UX (fly camera, arrows, crosshair, headlamp, grid) from earlier phases
- Choose and document the epsilon policy (decided: float, c_plane_epsilon = 1e-4 m; double for compile math is acceptable later)
- Debug view: cut the test world by a plane (axis offset or a polygon's plane, optional flip); pieces tinted blue (front), orange (back), white (on)
- Tests first: all-front, all-back, spanning, coplanar, nearly coplanar; area preserved; shared split edge
- Module docs updated

Out of scope: trees, compilers.

Stop when native AND WASM Verify pass. Do not start phase 04. Do not git commit/push.
```

## Scope

| In                                | Out                |
| --------------------------------- | ------------------ |
| Planes, classification, splitting | Splitter selection |
| Debug visualization               | Tree storage       |

## Verify

- [ ] `tut03_bsp_node_theory_tests` passes (classification, split, epsilon, area/winding preservation, partition counts)
- [ ] Debug split view works on native and WASM
- [ ] Arrow keys fly and turn without mouse capture; the crosshair shows while captured

## Freeze

- Epsilon policy and on-plane convention (document: front by default; lesson 04 refines by facing)
- `split_polygon` signature (inputs and outputs)

## Handoff

Phase 04 builds the solid node compiler on these primitives.
