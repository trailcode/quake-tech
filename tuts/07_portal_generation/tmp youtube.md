# tmp youtube: 07 Portal generation

Temporary video plan. Not part of the lesson docs.

## New concept

The renderer now finds the camera's leaf and draws only that leaf's PVS set, using a placeholder PVS where every leaf sees every leaf. The first half of portal building puts one oversized portal on every leaf-tree node's plane.

## On screen

- The test world with the initial portals: cyan edge frames by default
- **pvs** panel: **Draw the leaf tree (PVS leaves)**, **Color by leaf**, **Show initial portals** (on by default), **Fill all portal sheets** (off by default), **Lock render set (L)**
- Readouts: `Initial portals: N (one per node)`, "Camera leaf: N (empty space)" or "Camera leaf: none (SOLID space; nothing is drawn)", `PVS draws N of M leaves (placeholder: all)`
- **BSP tree** window with **Highlight:** **Node geom** / **Portal** radio buttons
- **Aux view** with **Hidden leaves** (off by default), its color picker and **Alpha** slider

## Shot list

1. Start `.\build\Release\tut07_portal_generation.exe`. Show the cyan portal edge frames through the world.
2. Read `PVS draws N of M leaves (placeholder: all)`. Say this is plumbing: the PVS is not real yet.
3. Fly around and read "Camera leaf: N" as it changes.
4. Turn off collision and fly into a wall (or a pillar): the readout says SOLID and the leaf view goes blank without crashing. Fly back out.
5. Tick **Fill all portal sheets** to show the stacked translucent quads, then untick it.
6. Untick **Show initial portals** to clear them, then tick it again.
7. Open **View > BSP tree**, choose **Highlight: Portal**, and hover a node: its portal is filled.
8. Open **View > Aux view** and tick **Hidden leaves**. With the placeholder PVS, nothing should be hidden; say that hidden leaves become visible from lesson 09-10 on.
9. Press **L** to lock the PVS draw set, fly around, press **L** again.
10. Repeat the camera leaf and portal shots in `tut07_portal_generation.html`.

## New compared with 06

Lesson 06 drew every leaf. This lesson draws through a PVS set (still all-ones) keyed by the camera leaf, and shows the oversized initial portals on the node planes.

## Setup

- Native: `.\build\Release\tut07_portal_generation.exe`
- WASM: `http://localhost:8000/tut07_portal_generation.html`
- World: the two-room test world with doorway tunnel and pillars
- Native `tut07_portal_generation.ini` next to the exe remembers portal and leaf-view checkboxes.

## Could confuse viewers

- The initial portals are huge sheets that cut through walls. Say lesson 08 clips them.
- "PVS draws N of M" with N equal to M is expected here, not a bug.
- The default is edges only; the filled sheets are optional.
