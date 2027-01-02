# 12 - CSG theory

<img src="../images/12-csg-theory.png" alt="12 - CSG theory: brushes on a flat floor" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut12_csg_theory.html)

## Goal

Understand union, intersection, and difference on solid BSP trees, so worlds can be built by combining and carving brushes instead of hand-listing polygons.

Reference code: `tuts/12_csg_theory/` (Visual Studio project **tut12_csg_theory**, tests `tut12_csg_theory_tests`). It is a snapshot of lesson 11 plus this lesson. File paths below are relative to that folder. The viewer is a flat floor and the CSG fixtures. It does not draw the hub, a BSP tree, portals, or a PVS.

## Why

World editors use CSG because the result is always legal: you start with solid and empty volumes, not loose faces. Quake maps are authored as **brushes** (convex polyhedra); complex rooms are many brushes, and openings are usually a difference that carves empty space through a wall. For generated worlds the same interface fits: a generator emits boxes (rooms, corridors) and carve operations, and CSG turns them into a clean polygon set for the compiler. That is also what portal clipping needs: solid wall volume so openings shrink to real doorways instead of full wall sheets (lesson 08).

## You will build

- `csg_bool`:
  - Truth tables
  - Frozen coplanar-face policy
- `csg_fixture`:
  - Two overlapping boxes (corner and aligned) plus a touching pair
  - Expected surviving fragments for union, intersection, and difference
- `csg_union` / `csg_intersection` / `csg_difference`:
  - The lesson operations the viewer and tests call
- `csg_clip2d`:
  - Optional 2D segment clip against a convex square
- Viewer:
  - Flat floor
  - **CSG** pane (View menu): **Object A** / **Object B** shapes (box, sphere, cone, tetrahedron, cylinder)
  - Placement, operation, and the result solid
- Tests (`Csg.*`) that check volumes and areas against an independent computation
- Design note: [src/doc/plans/csg-clipper.md](../../src/doc/plans/csg-clipper.md)

## Concepts

- **Brushes:**
  - A brush is a **convex** solid: the intersection of four or more half-spaces (planes)
  - Compound or concave scenery is several brushes, not one non-convex brush
  - Each brush owns a small BSP tree so any point is solid or empty with respect to it
  - Liquids, clip brushes, triggers, and hint brushes exist in Quake; this project only needs ordinary solid brushes
- **Boolean view:**
  - Treat solid as 1 and empty as 0
  - **Union** (OR) keeps space solid if either brush is solid
  - **Intersection** (AND) keeps space solid only if both are
  - **Difference** (A AND NOT B) keeps A's solid space that B does not cover

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/12-csg-booleans-dark.png">
  <img src="../images/12-csg-booleans.png" alt="Two overlapping squares. Union keeps space that is solid in either square. Intersection keeps only the overlap." width="740">
</picture>

- **Doing it with polygons:**
  - Clip A's polygons against B's tree and B's polygons against A's tree, keeping only the fragments that lie where the result's boundary should be
  - Union: A outside B plus B outside A
  - Intersection: A inside B plus B inside A
  - Difference: A outside B plus B inside A with **flipped** facing, so the carved walls point into the new empty space
- **Coplanar faces:**
  - When a face of A lies on a face of B, you must decide which copy to keep
  - Get it wrong and you get doubled or missing walls (z-fighting or holes)
  - Frozen policy: same-facing overlap keeps A's copy on union and intersection; difference drops both copies
  - Opposite-facing overlap on union drops both (the shared wall is interior)
- **Why difference is the tricky one.** The inverted faces must have both winding and plane normals flipped consistently, or later stages see back faces in empty space (illegal geometry, lesson 11).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/12-csg-difference-dark.png">
  <img src="../images/12-csg-difference.png" alt="Difference keeps A outside B and cuts away the overlap. The carved edges are B's faces, flipped so their normals point into the new hole." width="740">
</picture>

- **Output feeds the compiler.** The result is a polygon list with correct facing, ready for lesson 06's compiler.

## Steps

1. Use the lesson 11 frustum tests and world file from `quake-tech-lib` (`#include <cull/frustum.h> // lesson 11`, `#include <world/io.h> // lesson 11`). This lesson does not keep its own copies. Write the truth tables for the three operations on solid / empty.
2. Draw two overlapping squares and shade the three results; mark which edges survive and which flip.
3. Define the expected polygon sets for the 3D test boxes and store them as test fixtures.
4. (Optional) 2D prototype for segment clipping against a solid tree.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut12_csg_theory tut12_csg_theory_tests
.\build\Release\tut12_csg_theory.exe
ctest --test-dir build -C Release -R tut12 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `Csg.*` tests pass: truth tables, coplanar policy, corner / aligned / touching fixtures
- [ ] Fixture volumes match inclusion-exclusion and the divergence-theorem mesh volume; areas match the hand totals (corner union 42, intersection 6, difference 24)
- [ ] Difference fragments from B are the three carved cavity walls, flipped so the normal points into the hole
- [ ] You can state which fragments flip for difference and why
- [ ] `tut12_csg_theory.exe` calls `csg_union`, `csg_intersection`, or `csg_difference` on the first frame; a breakpoint there is hit
- [ ] The view is a flat floor and the CSG solid (A blue, B orange, flipped cavity walls magenta). No hub, BSP tree, portals, or PVS panel
- [ ] Object A and Object B can each be Box, Sphere, Cone, Tetrahedron, or Cylinder

**WASM**

- [ ] `http://localhost:8000/tut12_csg_theory.html` builds and shows the same flat floor and CSG result

## Common mistakes

- Forgetting to flip winding on carved faces
- Dropping coplanar faces instead of choosing one copy
- Assuming union is "just concatenate both polygon lists" (interior faces remain)

## Stretch

Think through carving a doorway into a wall brush: which operation, which brush order, what faces appear?

## Agent shortcut

[agents/reproduce/12-csg-theory.md](../../agents/reproduce/12-csg-theory.md)

## Next

[13-csg-brushes.md](13-csg-brushes.md)
