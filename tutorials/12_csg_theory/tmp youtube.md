# tmp youtube: 12 CSG theory

Temporary video plan. Not part of the lesson docs.

## New concept

Brushes are convex solids, and worlds can be built by combining them: union, intersection, and difference. The operations clip each solid's faces against the other and keep only the fragments on the result's boundary; difference flips the carved faces so they point into the new empty space.

## On screen

- A flat floor with the CSG solid: A blue, B orange, flipped difference walls magenta
- **pvs** panel, **CSG** section: **Show CSG result**, **Object A**, **Object B** (Box, Sphere, Cone, Tetrahedron, Cylinder), **Placement** (Corner overlap, Aligned overlap, Touching), **CSG operation** (Union, Intersection, Difference)
- Readouts: `Fragments N  volume N  area N`, `Triangles: N`
- Camera: Earth orbit (LMB), pan (RMB), zoom, **Camera mode** for FPV

## Shot list

1. Start `.\build\Release\tut12_csg_theory.exe`. Default is box A, box B, corner overlap, union. Orbit around the solid.
2. Read `Fragments / volume / area`.
3. Switch **CSG operation** to Intersection: only the overlap remains.
4. Switch to Difference: A minus B, with the carved cavity walls in magenta.
5. For box A and box B, check the fixture areas from the lesson: corner union 42, intersection 6, difference 24.
6. Switch **Placement** among Corner overlap, Aligned overlap, and Touching for each operation.
7. Change **Object A** and **Object B** to other shapes, such as Sphere and Cylinder.
8. Untick **Show CSG result** and tick it again.
9. Repeat union, intersection, and difference in `tut12_csg_theory.html`.

## New compared with 11

Lesson 11 finished the pipeline on hand-listed polygons. This lesson steps back to how that polygon input can be made: boolean operations on solid brushes. The viewer is a separate flat CSG view.

## Setup

- Native: `.\build\Release\tut12_csg_theory.exe`
- WASM: `http://localhost:8000/tut12_csg_theory.html`
- World: none of the room worlds; the CSG fixtures on a flat floor

## Could confuse viewers

- There is no hub, BSP tree, Aux view, portals, or PVS readout here. **View** only has **ImGui Demo**. Do not look for PVS.
- Magenta faces are the flipped faces from B in a difference.
- This lesson uses a convex clipper; lesson 13 replaces it with the tree clipper and builds a walkable world.
