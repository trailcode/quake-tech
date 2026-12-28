# tmp youtube: 13 CSG brushes

Temporary video plan. Not part of the lesson docs.

## New concept

Brushes with their own BSP trees and a tree clipper that keeps or discards fragments by where they land in another brush. A scripted world is built from brushes: an outer solid hull, minus the union of two room cavities, minus a doorway carved through the shared wall. That world then goes through the full pipeline: leaf compile, portals, PVS, frustum culling, and save/load.

## On screen

- The compiled CSG rooms world: two rooms joined by a doorway, starting in room A looking through the doorway
- **pvs** panel, **CSG world** section: "Rooms and doorway carved from brushes, then compiled.", **Rebuild CSG world**, `Brush N ms  clip N ms  faces N`, `CSG compile leaf N ms  portal N ms  PVS N ms`, `CSG leaves N  portals N  PVS pairs N  sealed yes/no`
- Lesson 11 readouts and controls: `Cull: PVS / frustum / portal / drawn`, **Portal frustum cull**, **File > Save world** / **Load world**
- **View** menu: **BSP tree**, **Aux view**, **Annotation colors**; Aux view **Hidden leaves**, **Active portals**, **Camera frustum**

## Shot list

1. Start `.\build\Release\tut13_csg_brushes.exe` in room A, looking through the doorway.
2. Show the **CSG world** timings and `sealed yes`.
3. Walk through the doorway into room B. Read the PVS / frustum counts as you turn.
4. Turn on **Color by leaf** if it is off, and open **Aux view** with **Hidden leaves** to show the PVS and frustum set from outside.
5. Tick **Show clipped portals**: portals sit at the carved doorway, not on full wall sheets.
6. Click **Rebuild CSG world**: timings and sealed status refresh, and the world stays walkable.
7. **File > Save world**, then **File > Load world**; the view is the same.
8. Optionally repeat the lesson 11 **Portal frustum cull** steps.
9. Repeat the walk and the CSG world readouts in `tut13_csg_brushes.html`; counts should match.

## New compared with 11

Lesson 12 showed CSG operations on two fixture solids. This lesson builds brushes with trees, clips them with the tree clipper, and turns a scripted brush world into a compiled, portal-clipped, PVS-culled level you can walk.

## Setup

- Native: `.\build\Release\tut13_csg_brushes.exe`
- WASM: `http://localhost:8000/tut13_csg_brushes.html`; the bundled world is preloaded as `/worlds/test_world.pvsb`
- World: the scripted CSG rooms world (`csg_scripted_rooms_world`)
- Native `tut13_csg_brushes.ini` next to the exe remembers checkboxes.

## Could confuse viewers

- The world looks like the lesson 02 two-room world, but it is generated from brushes by CSG, not hand-listed.
- **Rebuild CSG world** rebuilds the same scripted world; it is not a random generator.
- The application `pvs.exe` generates a seeded random rooms world; that is separate from this lesson's snapshot.
