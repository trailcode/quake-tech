# 03 - BSP node theory

<img src="../images/03-bsp-node-theory.png" alt="03 - BSP node theory: a world split by a plane, colored orange and blue, with a green wireframe plane" width="775">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut03_bsp_node_theory.html)

Reference code: `tuts/03_bsp_node_theory/` (Visual Studio project **tut03_bsp_node_theory**, tests `tut03_bsp_node_theory_tests`). It is a snapshot of lesson 02 plus this lesson. File paths below are relative to that folder.

## Goal

Understand how a node-based BSP tree orders and partitions polygons, and build the geometry primitives the compiler needs: planes, point/polygon classification, and polygon splitting.

## Why

Drawing a level in the right order each frame is expensive if you sort every polygon by distance, and distance sorting is not even always correct (two polygons can each be both nearer and farther than the other). A BSP tree moves that ordering work to compile time. It also gives cheap culling and collision. All of it rests on one question asked millions of times: *which side of this plane is that thing on?*

## You will build

- `geom/plane`:
  - Plane from a polygon
  - `classify_point`:
    - Signed distance
  - `polygon_contains_point` (not used in this lesson; later tutorials use it for segment queries and face picking)
- `geom/aabb`:
  - Axis-aligned box with inclusive corners `lo` and `hi`
  - `center`, `extent`, and `half_extent`
  - `polygon_bounds` returns that box
- `classify_polygon`:
  - Front, back, on-plane, or spanning
  - One epsilon policy
- `split_polygon`:
  - Cut a spanning polygon into a front piece and a back piece
  - Shared vertices on the plane
  - Pieces keep the winding and the polygon's color (this project's polygons carry one flat color, so there is nothing to interpolate yet; add that when vertices get UVs)
- `partition_polygons`:
  - Sort a polygon list against a plane into front, back, and on-plane lists
  - Split the spanning ones
  - One step of the BSP recursion in lesson 04
- Tests for all of the above, including degenerate and epsilon cases
- A debug view in a **Split plane** pane:
  - Cut the test world by a plane
  - Tint front, back, and on-plane pieces
  - Draw the split plane as a green unfilled wireframe clipped to a box 1.5 times the world AABB
  - Plane combo: X, Y, Z, or 35 deg on all axes
  - Start zoomed out so both rooms and the cut are on screen
- On paper: split a small floor plan by hand

## Concepts

- **Every polygon lies on an infinite plane.**
   - Use polygon planes as the splitters.
- **Splitting:**
  - Pick a splitter
  - Sort every other polygon into a *front list* and a *back list*
  - **Split** any that straddle the plane
  - Recurse on each list
  - Each polygon used as a splitter leaves the lists, so the recursion ends with empty lists

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/03-split-polygon-dark.png">
  <img src="../images/03-split-polygon.png" alt="Polygons classified against a plane as front, back, on-plane, or spanning. A spanning polygon splits into a front piece and a back piece that keep the counterclockwise winding and share the cut edge." width="740">
</picture>

- **The tree:**
  - Each node stores its splitter polygon and has a front and a back child
  - Walking it with a viewpoint gives a correct far-to-near (or near-to-far) order with no per-frame sorting
- **On-plane polygons:**
  - Need a rule
  - This lesson: send them to the front list
  - Lesson 04 refines it using normals
- **Solid node tree:**
  - Instead of ending branches with nothing, mark them
  - A *back* branch with no more polygons is **solid** space (inside a wall)
  - A *front* branch is **empty** space
  - Any point can then be classified solid or empty by walking the tree, which later gives line-of-sight and collision for free

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/03-solid-node-dark.png">
  <img src="../images/03-solid-node.png" alt="A wall face looks into the empty room, and the space behind it is solid. A node marks a front branch with no polygons left as empty, and a back branch with no polygons left as solid." width="740">
</picture>

- **Legal geometry:**
  - Front faces point into empty space
  - Empty space is on the front of every face that bounds it
  - This is why polygon winding and normals matter
- **Indexed triangles:**
  - The compiler uses whole convex polygons
  - Convert to indexed triangle lists only when preparing GPU buffers
- **AABB:**
  - Inclusive corners `lo` and `hi`
  - `polygon_bounds` is the world box of a polygon list
  - Later lessons clip overlays, build portals, and fit the aux camera to that box
- **Precision:**
  - Points that are almost on a plane must be treated as on it, or splits explode into slivers
  - Choose one epsilon policy and keep it central
  - This project's choice (recorded in `geom/plane.h` and [plans/bsp-pipeline.md](../../src/doc/plans/bsp-pipeline.md)): `float` math, one `c_plane_epsilon` of 1e-4 m, used by `classify_point`, `classify_polygon`, and `split_polygon` alike
  - If lesson 04 or later produces sliver polygons, revisit with `double`
- **Polygon normals and area:**
  - `Convex_poly` comes from `quake-tech-lib` (`#include <geom/polygon.h> // lesson 02`)
  - Its Newell normal stays valid when a split piece starts with collinear vertices
  - `area()` is how you test that a split keeps the original area

## Steps

1. Use the lesson 02 polygon, mesh, sky, camera, and nav cursor from `quake-tech-lib`: `#include <geom/polygon.h> // lesson 02`, `#include <geom/mesh.h> // lesson 02`, `#include <render/sky.h> // lesson 02`, `#include <render/camera.h> // lesson 02`, and `#include <ui/nav_cursor.h> // lesson 02`. This lesson does not keep its own copies.
2. Add `Plane` (unit normal + distance, `dot(normal, p) == distance`), `plane_from_polygon`, `classify_point` with `c_plane_epsilon`, and `polygon_contains_point` (`geom/plane.h` / `.cpp`). `polygon_contains_point` is not used in this lesson; later tutorials use it for segment queries and face picking. Add `Aabb` (`geom/aabb.h`) with `lo` / `hi`, and make `polygon_bounds` return it.
3. Add polygon classification built on point classification (count front / back / on). A vertex on the plane counts for neither side.
4. Write the failing tests first (`tests/geom_plane_test.cpp`): all front, all back, spanning, coplanar, nearly coplanar, touching from the front.
5. Implement `split_polygon`; assert the two pieces have the original area (within tolerance), keep the winding, and share the split edge.
6. Add `partition_polygons` and test it on the lesson 02 world: cutting at x = 3 splits four polygons (room A's floor, ceiling, and two side walls) into 15 front and 5 back pieces; the plane x = 6 holds the six shared-wall pieces on the plane.
7. Prepare input: compute each polygon's plane and normal. A "used as splitter" flag comes later.
8. Add the debug view in `tut03.cpp` in a **Split plane** pane (View menu): partition the world against a chosen plane, tint the pieces by side, and draw the split plane as a green unfilled wireframe clipped to a box 1.5 times the world AABB. The **Plane** combo offers X, Y, Z, and **35 deg on all axes**. **World** keeps polygon and triangle counts. Start the camera zoomed out so both rooms and the cut are on screen.
9. Hand-split the floor plan from lesson 02 and check your drawing against the debug view.

## Check yourself

**Native**

```powershell
cmake --build build --config Release --target tut03_bsp_node_theory tut03_bsp_node_theory_tests
.\build\Release\tut03_bsp_node_theory.exe
ctest --test-dir build -C Release -R tut03 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut03_bsp_node_theory_tests` passes (`GeomPlane.*`, `GeomPolygon.*`: plane, classification, splitting, epsilon)
- [ ] Split pieces preserve total area and winding
- [ ] The viewer starts zoomed out on the whole two-room world. The **Split plane** pane has **Split world by a plane** with **Plane** X and offset 3: room A is cut in two tints (blue in front, orange behind) with a green unfilled wireframe through the cut; the counts read 15 front, 5 back, 0 on, 4 split. **Plane** **35 deg on all axes** tilts that wireframe off X, Y, and Z
- [ ] Viewer controls from lesson 02 still work: arrow keys fly and turn without capturing the mouse, and the crosshair shows at the center while the mouse is captured
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut03_bsp_node_theory.html` shows the same split view with the same controls

## Common mistakes

- No epsilon, or an epsilon that differs between classify and split
- Splitting without interpolating UV / color, leaving seams
- Reversing the winding on one piece
- Treating coplanar polygons as spanning (infinite recursion later)

## Stretch

Print the number of fragments produced when the same polygon set is split by each candidate splitter. That is the raw data for the next lesson's splitter choice.

## Agent shortcut

[agents/reproduce/03-bsp-node-theory.md](../../agents/reproduce/03-bsp-node-theory.md)

## Next

[04-bsp-node-compiler.md](04-bsp-node-compiler.md)
