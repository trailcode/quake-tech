# 13 - CSG brushes

<img src="../images/13-csg-brushes.png" alt="13 - CSG brushes: a small world built from brushes" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut13_csg_brushes.html)

## Goal

Implement brushes and the BSP tree clipper, and build a small world from brush operations that compiles, portals, PVS-culls, and renders through the whole pipeline.

## Why

This closes the loop the way Quake does: brushes in, QBSP-style compile to polygons and a solid-leaf tree, then portals, PVS, and draw. Wall interiors are solid, so clipped portals match carved openings (doorways), not thin wall sheets. It is also where the application's world generator will plug in (the application itself is defined later).

## You will build

- `csg_brush`:
  - Faces, bounds, transform, and an owned BSP tree
  - Build a box brush from dimensions
- Compiler changes:
  - Build a tree **per brush**
  - Accept polygons with extra attributes
- `csg_clip`:
  - Tree clipper that keeps or discards polygon fragments by their position in another brush's tree
  - A "deleted" record per polygon so partial results combine correctly
- Operations:
  - Union, intersection, difference
  - `invert_polys` for difference
- `copy_tree` so a brush can be reused or transformed without sharing state
- A tiny world script:
  - Rooms and corridors as unions
  - Doors as differences
  - Compile it with lessons 06-10
- Viewer:
  - **CSG** pane (View menu): **Rebuild CSG world**, brush/clip timings, sealed status
- Tests:
  - Area/volume of results
  - No illegal geometry
  - Round trip through `world_io`

## Concepts

- **Brush structure:**
  - A convex polyhedron
  - A transform matrix
  - World-space bounds (fast "do these two brushes even touch?" rejection)
  - A face list (one polygon per bounding plane, outward or inward consistently)
  - A BSP tree built from those faces
  - A box brush is the usual primitive; four or more planes define any convex brush
- **Applying the transform.** Bake the matrix into the face vertices before building the tree so later stages deal with world space only.
- **Adding the new functionality.** The polygon-adding path gains an extended variant that records which brush a polygon came from and its facing.
- **The tree clipper:**
  - Push a polygon down the other brush's tree
  - Split on spanning
  - Classify the pieces that land in solid versus empty leaves
  - Mark the discarded pieces so nothing is counted twice
  - The clipper needs a per-polygon deleted flag array because splitting creates new polygons while others are retired
- **Inversion:**
  - Difference flips the part of B that remains
  - Invert both winding and plane

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/13-brush-carve-dark.png">
  <img src="../images/13-brush-carve.png" alt="Walls start as convex solid brushes. Subtracting a door brush carves a doorway, and the new faces point into that opening." width="740">
</picture>

- **Reuse and copying:**
  - Clipping destroys polygons it discards
  - Copy trees or polygon lists before clipping when a brush will be used again
- **Generation hook:**
  - A generator can place and carve brushes without knowing about trees
  - CSG produces legal geometry, and the compiler plus PVS tools take it from there

## Steps

1. Use the lesson 12 CSG rules and 2D clip prototype from `quake-tech-lib` (`#include <csg/bool.h> // lesson 12`, `#include <csg/clip2d.h> // lesson 12`). This lesson does not keep its own copies. Build the box brush and test its tree classification.
2. Implement the clipper over a single other tree; test keep-outside and keep-inside on boxes.
3. Add the three operations and `invert_polys`; test results against the lesson 12 fixtures.
4. Add `copy_tree` and the deleted-flags bookkeeping; test that brushes are reusable.
5. Build the rooms-and-corridors script, compile it with lessons 06-10, and walk that world in the lesson 11 viewer.
6. Run the validator; the result must be sealed and legal.

## Check yourself

**Native**

- [ ] `Csg` tests pass: union / intersection / difference volumes, brush reuse, no illegal geometry
- [ ] The scripted world compiles through the full pipeline; PVS counts and timings are logged
- [ ] The viewer walks the compiled CSG rooms world with the lesson 11 PVS / frustum / save-load path
- [ ] **Aux view** **Hidden leaves** draws culled leaves in one adjustable transparent color (default blue). **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px) with a separate color. It does not draw in the main view

**WASM**

- [ ] The same compiled CSG rooms world walks on native and WASM; counts match for the same camera pose

## Common mistakes

- Reusing a brush after the clipper consumed its polygons
- Not baking the transform before building the tree
- Dropping coplanar faces silently
- Skipping validation and trusting the result to be sealed

## Stretch

Add a generator experiment: random room placement plus corridor carving; measure compile time and PVS size versus room count. Decide from the numbers what the application should do offline versus at startup.

## Agent shortcut

[agents/reproduce/13-csg-brushes.md](../../agents/reproduce/13-csg-brushes.md)

## Next

The application: [architecture.md](../../src/doc/architecture.md). Native `.\build\Release\quake-tech.exe`; WASM `quake-tech.html`.
