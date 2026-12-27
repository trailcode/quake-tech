# 03 - BSP node theory

**Outcome:** Plane, point/polygon classification with a single epsilon policy, and polygon splitting, fully tested. Tutorial: [03-bsp-node-theory.md](../../docs/tutorials/03-bsp-node-theory.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 03 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 03-bsp-node-theory.md
- src/doc/architecture.md, src/doc/geom_polygon.md

Goal:
- New folder tuts/03_bsp_node_theory/ = copy of tuts/02_camera_polygons/ plus this phase; add pvs_add_tutorial(03_bsp_node_theory tut03_bsp_node_theory ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in its tests/ folder -> tut03_bsp_node_theory_tests. Drop any test file that is unchanged from an earlier lesson
- geom/polygon, geom/mesh, render/sky, render/camera, and ui/nav_cursor:
  - Reuse the lesson 02 modules from quake-tech-lib (`#include <geom/polygon.h> // lesson 02`, `#include <ui/nav_cursor.h> // lesson 02`)
  - Do not keep local copies
- geom/plane:
  - Plane
  - classify_point (front / back / on) with one central epsilon:
    - Signed distance
  - polygon_contains_point (unused in this lesson; later tutorials use it)
- geom/aabb:
  - Axis-aligned box (`lo` / `hi`)
  - center, extent, half_extent
  - polygon_bounds returns Aabb
- classify_polygon:
  - Front / back / on / spanning
- split_polygon:
  - Front and back pieces
  - New vertices on the plane
  - Interpolate per-vertex data when it exists (polygons carry one flat color today, so copy it)
  - Preserve winding and the "used as splitter" flag copy hook
- partition_polygons:
  - Front / back / on lists
  - Spanning polygons split
  - Reports split_count
- Keep the cross-phase UX (fly camera, arrows, crosshair, headlamp, grid) from earlier phases
- Choose and document the epsilon policy (decided: float, c_plane_epsilon = 1e-4 m; double for compile math is acceptable later)
- Debug view in a **Split plane** pane (World keeps polygon and triangle counts):
  - Cut the test world by a plane (axis offset or a polygon's plane, optional flip)
  - Pieces tinted blue (front), orange (back), white (on)
  - Draw the split plane as a green unfilled wireframe clipped to a box 1.5 times the world AABB
  - Plane combo: X, Y, Z, or 35 deg on all axes
  - Start the camera zoomed out so both rooms and the cut are on screen
- Tests first:
  - All-front, all-back, spanning, coplanar, nearly coplanar
  - Area preserved
  - Shared split edge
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
