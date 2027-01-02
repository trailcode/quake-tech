# 07 - Portal generation

<img src="../images/07-portal-generation.png" alt="07 - Portal generation: the leaf world" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut07_portal_generation.html)

## Goal

Render using a leaf's visibility set (with a placeholder PVS), and build the first half of portal generation: an initial, oversized portal on every node's plane.

Reference code: `tuts/07_portal_generation/` (Visual Studio project **tut07_portal_generation**, tests `tut07_portal_generation_tests`). It is a snapshot of lesson 06 plus this lesson. File paths below are relative to that folder.

## Why

A PVS answers "which leaves can I see from here?", but what gets computed is built from **portals**, the openings through which one leaf sees the next. Before computing anything, the renderer should already consume a PVS so you know the output format you are producing.

## You will build

- `pvs_set.h/.cpp`:
  - Per-leaf visibility bit matrix
  - Placeholder where every leaf sees every leaf
  - `render_world` is the consumer; lesson 10 is the real producer
- `render_world` v2:
  - `leaf_ranges_visible` picks the triangle ranges for the leaves the camera leaf can see
  - An empty list (camera in solid) draws nothing
- `bsp_find_leaf`:
  - Iterative (a loop, no recursion)
  - On-plane counts as front
  - Solid returns -1
- `portal_build.h/.cpp`:
  - `portal_large_quad` (an oversized square on a plane)
  - `build_initial_portals` (one portal per leaf-tree node)
  - `Portal` holds the polygon, the plane, and the node index (lesson 08 rewrites the list in place)
- Viewer:
  - "Show initial portals" draws each oversized portal as a blue edge frame (optional "Fill all portal sheets" restores the stacked translucent quads). **Annotation colors** **Portal edges** changes that wire color. **Thickness** and the **Pixels** / **Points** choice set the stroke width. The wires are a screen-space stroke with a soft fringe, so they stay the same width when zoomed out. Hovering a wall face recolors the initial portal on that plane; **Portal (hover)** sets that color (default green). **Highlight glow** blooms that wire, plus tree/look portal accents and the face outline; **Glow intensity** and **Glow radius** set the bloom
  - **Node geom** / **Portal** radios in **BSP tree options** (`tut07.cpp`) choose the highlight; Portal fills the selected portal
  - ImGui shows the camera leaf id and "PVS draws N of M leaves"
  - **L** (or "Lock render set") freezes the current PVS draw set and turns collision off until unlocked
  - Native `tut07_portal_generation.imgui.ini` / `tut07_portal_generation.ini` next to the exe
  - **Annotation colors** (View menu, from lesson 04) also picks portal fill, edge, tree, look, and hover colors, plus **Highlight glow**
- Tests (`Portals.*`):
  - Large quad on plane / covers bounds / normal match
  - One portal per node
  - Leaf finder vs solid classification
  - Placeholder PVS
  - Solid camera draws nothing

## Concepts

- **Find the leaf, then draw its set:**
  - Per frame: walk the tree with the camera position (check the child kind before you move; on-plane counts as front; reaching solid means the camera is inside a wall and nothing is drawn)
  - Then draw the PVS leaves for that leaf, not the whole tree
  - A loop instead of recursion removes call overhead and any chance of stack overflow on huge levels
- **What a portal is:**
  - Because leaves are convex, any opening between two leaves is a convex polygon lying on one of the splitting planes
  - That polygon is the portal
- **Where portals come from:**
  - Every node's plane splits space
  - The part of that plane that is *empty on both sides* is a portal between the leaves on either side
  - Pad the world AABB 25%, start from a square that covers that padded box, and let the tree trim it (lesson 08)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/07-portal-opening-dark.png">
  <img src="../images/07-portal-opening.png" alt="Two leaves meet at an empty doorway. The portal is the convex opening on the splitting plane, empty on both sides." width="740">
</picture>

- **Initial portal construction:**
  - Build a covering square on the plane from its normal
  - Pad the world AABB 25% on each axis, then pick an axis not parallel to the normal, derive two perpendicular edge directions, and size the square from the padded box (half-size = half the padded diagonal)
  - Winding must agree with the plane normal

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/07-initial-portal-dark.png">
  <img src="../images/07-initial-portal.png" alt="An initial portal is a square on the node plane. The world box is padded 25 percent, and the square side is the padded diagonal, so the square covers the padded world until lesson 08 trims it." width="740">
</picture>

- **Placeholder PVS:**
  - Every leaf sees every leaf, including itself
  - The bit packing matches the RLE codec from lesson 06
  - The ImGui line "PVS draws N of M leaves" proves the plumbing before real data exists.

## Steps

1. Use the lesson 06 leaf-tree types and RLE codec from `quake-tech-lib` (`#include <bsp/leaf_tree.h> // lesson 06`, `#include <pvs/encode_rle.h> // lesson 06`). This lesson does not keep its own copies. Confirm `bsp_find_leaf` is a loop (not recursion); test it against solid classification and leaf faces.
2. Add `pvs_set` (placeholder all-ones) and `leaf_ranges_visible`; test that a solid camera leaf yields an empty range list.
3. Implement `portal_large_quad`; test coplanarity, normal agreement, and that every box corner projects inside the square.
4. Create one initial portal per leaf-tree node and draw the blue edge frames (`Overlay_slot::Portal_edges`). Optional fills go to `Overlay_slot::Portals`.
5. Hold the portal list in a `std::vector<Portal>` that lesson 08 can filter and rewrite.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut07_portal_generation tut07_portal_generation_tests
.\build\Release\tut07_portal_generation.exe
ctest --test-dir build -C Release -R tut07 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut07_portal_generation_tests` passes: `Portals.*` (large quad, leaf finder, placeholder PVS, solid camera draws nothing), plus the earlier tests this snapshot updates
- [ ] ImGui shows "Camera leaf: N" in empty space and "Camera leaf: none (SOLID...)" when you fly into a wall; the leaf view goes blank in solid space and does not crash
- [ ] "PVS draws 5 of 5 leaves (placeholder: all)" at the default balance weight (leaf count matches lesson 06)
- [ ] "Show initial portals" draws blue edge frames a little past the world; turning it off clears them. Hovering a wall face turns that plane's initial portal wire green and blooms it. **Annotation colors** **Portal (hover)** changes that color, **Highlight glow** / **Glow intensity** / **Glow radius** change the bloom, and **Thickness** changes the stroke, in pixels or points. **Fill all portal sheets** shows the translucent fills
- [ ] L locks the current PVS draw set (collision off); L again unlocks; the checkbox matches
- [ ] **Aux view** **Hidden leaves** (default off) draws leaves the main camera is not drawing as one transparent color (default blue). The color picker and **Alpha** slider change that fill. **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px) with a separate color. It does not draw in the main view
- [ ] The arrow keys fly and turn, and the crosshair shows while the mouse is captured (cross-phase UX)
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut07_portal_generation.html` builds and runs; the camera leaf id updates as you fly; debug portals are visible

## Common mistakes

- Large quad built with a degenerate axis (normal parallel to the helper vector)
- Quad too small for the world, leaving gaps after clipping
- Recursive tree walk that overflows the stack on a large level
- Not handling the on-plane case consistently with the compiler
- Drawing the whole leaf mesh when the camera is in solid space (draw an empty range list instead)

## Stretch

Display the number of leaves a placeholder PVS draws versus the total, to prove the plumbing before real data exists. (The viewer already does this.)

## Agent shortcut

[agents/reproduce/07-portal-generation.md](../../agents/reproduce/07-portal-generation.md)

## Next

[08-portal-clipping.md](08-portal-clipping.md)
