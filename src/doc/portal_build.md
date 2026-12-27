# `portal/build` (types in `quake-tech-lib/include/portal/portal.h`, operations in `portal/ops.h` / `ops.cpp`; lesson 07 keeps `portal_build.*`)

Portal generation for the solid leaf tree. Lessons: [06-portal-generation.md](../../docs/tutorials/06-portal-generation.md), [07-portal-clipping.md](../../docs/tutorials/07-portal-clipping.md). CPU-only (no WebGPU), so the tests in `tests/portal_build_test.cpp` (suite `Portals`) run without a window. `#include <portal/ops.h>` for the generators (`ops.h` includes `portal/portal.h`). Include `<portal/portal.h>` when only `Portal` / `Portal_set` are needed.

## API

| Member                                     | Purpose                                                                                       |
| ------------------------------------------ | --------------------------------------------------------------------------------------------- |
| `Portal` (`portal/portal.h`)               | `polygon`, `plane`, `node`, `leaf_a` / `leaf_b` (empty leaves on the front / back of `plane`) |
| `Portal_set`                               | Final `portals` plus `by_leaf` (per-leaf index lists into `portals`)                          |
| `portal_large_quad(plane, box)`            | Oversized square on `plane` covering the world AABB after a 25% pad                           |
| `build_initial_portals(tree, box)`         | One oversized portal per leaf-tree node                                                       |
| `clip_portal_to_plane(plane, poly, front)` | Keep the front or back piece of a portal polygon (lesson 03 split)                            |
| `build_portals(tree, box)`                 | Clip initials from the root, keep two-leaf openings, dedupe, attach to leaves                 |
| `pick_portal(portals, origin, dir, dist)`  | Nearest portal hit from either side                                                           |

## Rules

- **Initial quads.** Same as lesson 06: pad the world AABB 25% on each axis, then cover that padded box. Helper axis not parallel to the normal, half-size half the padded diagonal, winding matches the plane.
- **Clip from the root.** Walking from the root clips each portal by every ancestor and every descendant plane. Solid children discard the fragment. A leaf child records that leaf as an owner.
- **Classification.** Front / back recurse to that child. Spanning splits and sends each half down its side (a solid back drops the back half). On-plane (same epsilon as the leaf compiler) sends the fragment down the front, then each survivor down the back, so a portal can collect one leaf on each side of its plane.
- **Keep.** Exactly two leaf owners, at least three vertices, positive area. Same unordered leaf pair: keep the larger area (a smaller fragment bridging the same pair is leftover from another node's oversized portal).
- **Leaf sides.** `leaf_a` is on the front of `plane`, `leaf_b` on the back (ordered from leaf bounds centers).
- **Thick test walls.** The two-room world uses a 0.25 m shared wall and a doorway tunnel. Clipped portals are door-sized (about 1 x 2.2); the tunnel may add a second portal in the chain.

## Used by

`tuts/07_portal_clipping/tut07.cpp` rebuilds `Portal_set` with the leaf tree and draws the clipped portals (`Overlay_slot::Portals`, cyan fill, alpha 0.45, lifted both ways; blue screen-space wires on `Overlay_slot::Portal_edges` (default 2 px; Annotation colors Thickness)). An optional "Show initial portals" toggle draws the oversized purple sheets for comparison. That checkbox starts off each run and is not stored in the per-exe `.ini`. With the toggle on, hovering a wall face draws the initial portal on that plane as a screen-space wire in the hover color (default green; Annotation colors **Portal (hover)**) and blooms it. Tree and look portal accents bloom as well. ImGui shows counts, the camera leaf's portal neighbors, and the usual FPV / tree accents. Lesson 06 draws every initial portal as a blue wire and recolors the hovered plane's wire the same way.

## Direction

Lesson 08 duplicates each portal into one-way records and starts the PVS calculator; see [pvs_calc.md](pvs_calc.md).
