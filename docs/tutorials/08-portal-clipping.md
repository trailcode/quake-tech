# 08 - Portal clipping

<img src="../images/08-portal-clipping.png" alt="08 - Portal clipping: a clipped portal between rooms" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut08_portal_clipping.html)

## Goal

Trim every initial portal against the tree until only real openings between two empty leaves remain, and assign each surviving portal to its two leaves with duplicates removed.

## Why

The oversized portals from lesson 07 are wrong almost everywhere: they poke through walls and into solid space. Pushing them through the tree discards the bad parts and leaves the polygons through which light (and sight) can pass between neighboring leaves.

**Solid-backed openings.** Clip drops fragments that end in solid. The test world uses a thick shared wall and a doorway tunnel, so empty meets empty only through the door: clipped portals are door-sized (the tunnel may be its own leaf, so you may see two portals in a chain). That matches Quake brushes (convex solids); lessons 12-13 make brushes the editor input.

## You will build

- `portal_build` part 2:
  - Clip a portal polygon against the plane of every ancestor node
  - Push the fragments down both sides of the tree
- A four-way classification for portal-vs-plane:
  - Front, back, spanning, on plane
  - Polygon split on spanning
- Portal-to-leaf assignment
- Duplicate detection and removal
- Debug draw:
  - Final portals
  - Per-leaf portal count in ImGui
- Viewer:
  - **L** (or "Lock render set") freezes the current PVS draw set and turns collision off until unlocked
  - Native `tut08_portal_clipping.imgui.ini` / `tut08_portal_clipping.ini` next to the exe
  - **Annotation colors** (View menu) includes clipped portal fill and edge colors, edge **Thickness** in pixels or points, plus tree/look/initial portal accents, **Portal (hover)**, and **Highlight glow**
  - With **Show initial portals** on, hovering a wall face draws that plane's initial portal wire in the hover color (default green) and blooms it. Tree and look portal accents bloom too
- Tests with hand-checked worlds (two rooms and one doorway has exactly one portal)

## Concepts

- **Clip to the node's ancestors first.** A portal on a node's plane must first be bounded by every ancestor plane so it stays inside that node's region of space.
- **Push down the tree:**
  - At each node below, classify the portal against the node's plane
  - Front goes to the front child
  - Back goes to the back child
  - Spanning is split and both halves continue
  - On-plane needs a tie-break rule that matches the compiler's on-plane rule so the pieces are not lost or doubled
- **Where fragments end:**
  - A fragment that reaches solid space is discarded
  - A fragment that comes to rest in an empty leaf on each side of its plane is a portal between those two leaves and is kept

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/08-portal-clip-dark.png">
  <img src="../images/08-portal-clip.png" alt="The initial portal square covers the padded world and runs through solid wall. Clipping discards fragments that end in solid and keeps the doorway between two empty leaves." width="740">
</picture>

- **Duplicates:**
  - The same opening is reachable from more than one node's plane work
  - Detect equal polygons (same plane, same vertices within epsilon, either winding) and keep one
- **Cleanup.** Remove portals that collapsed to fewer than three vertices after clipping.
- **Sanity checks:**
  - Each kept portal has an empty leaf on both sides
  - The number of portals per leaf is small and usually at least one
- **Openings need volume:**
  - A portal's shape is the cross-section of empty-empty adjacency on a plane
  - Solid wall volume (thick faces / brushes) is what keeps that cross-section to the doorway

## Steps

1. Use the lesson 07 PVS container from `quake-tech-lib` (`#include <pvs/set.h> // lesson 07`). This lesson does not keep its own copy. Write `clip_portal_to_plane` (keep front / keep back) on top of lesson 03's split.
2. Clip every initial portal by its ancestors.
3. Push the result down the tree; discard solid fragments; gather portals that sit between two leaves.
4. Detect and remove duplicates; remove degenerate polygons.
5. Attach portals to the two leaves they connect; show a graph of connectivity.
6. Test on small hand-built worlds; then on the lesson 02 test world.

## Check yourself

**Native**

- [ ] `Portals` tests pass: counts for hand-built worlds, no portal in solid space, duplicates removed (two rooms + thick doorway -> door-sized portal(s))
- [ ] Every non-solid leaf has at least one portal in the test world
- [ ] L locks the current PVS draw set (collision off); L again unlocks; the checkbox matches
- [ ] **Aux view** **Hidden leaves** draws culled leaves in one adjustable transparent color (default blue). Uncheck to hide. **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px). It does not draw in the main view

**WASM**

- [ ] Final portals draw the same shapes as native; leaf connectivity readout matches

## Common mistakes

- Different on-plane rule than the compiler (lost or duplicate portals)
- Epsilon too tight in duplicate detection (near-duplicates survive)
- Discarding fragments that touch solid on only one side
- Mutating the master list while iterating it

## Stretch

Render the leaf graph and verify it is connected for a sealed level; a disconnected leaf is usually a compile or geometry bug.

## Agent shortcut

[agents/reproduce/08-portal-clipping.md](../../agents/reproduce/08-portal-clipping.md)

## Next

[09-pvs-theory.md](09-pvs-theory.md)
