# tmp youtube: 08 Portal clipping

Temporary video plan. Not part of the lesson docs.

## New concept

Each oversized portal is clipped by its ancestor planes and pushed down the tree. Fragments that end in solid space are dropped, fragments between two empty leaves are kept, and duplicates are removed. What remains are the real openings, such as the doorway.

## On screen

- The test world with clipped portals: cyan fills with white edges at openings (doorway and gaps around the pillars). Initial portals are purple sheets when shown.
- **pvs** panel: **Show clipped portals** (on by default), **Show initial portals** (off by default)
- Readouts: `Portals: N clipped  (N initial oversized)`, "Camera leaf: N", `Camera leaf portals: N` followed by `portal N -> leaf N` lines
- **BSP tree** window with **Highlight:** **Portal**
- **Aux view** with **Hidden leaves**

## Shot list

1. Start with `tut07_portal_generation.exe` for a few seconds: oversized initial portal frames.
2. Start `.\build\Release\tut08_portal_clipping.exe`. The clipped portals are on by default. Orbit so the doorway portal is clear.
3. Read `Portals: N clipped (N initial oversized)` and compare the two counts.
4. Tick **Show initial portals** so the purple oversized sheets show next to the clipped doorway portals. Untick it.
5. Fly to the doorway: the clipped portal is door-sized. The doorway tunnel may be its own leaf, so there may be two portals in a chain.
6. Read `Camera leaf portals: N` and the `portal N -> leaf N` list as you move between leaves.
7. Untick **Show clipped portals** and tick it again.
8. Open **View > BSP tree**, choose **Highlight: Portal**, and hover nodes to fill their portals.
9. Repeat the clipped doorway shot in `tut08_portal_clipping.html`.

## New compared with 07

Lesson 07 showed oversized portals on every node plane. This lesson shows them trimmed to real openings, assigned to the two leaves they connect, which is what the PVS calculation uses.

## Setup

- Native: `.\build\Release\tut08_portal_clipping.exe` (and tut07 for the before shot)
- WASM: `http://localhost:8000/tut08_portal_clipping.html`
- World: the two-room test world with the thick shared wall and doorway tunnel
- Native `tut08_portal_clipping.ini` next to the exe remembers the portal checkboxes.

## Could confuse viewers

- The PVS is still the placeholder (`PVS draws N of M leaves (placeholder: all)`). Clipped portals are not visibility yet.
- Two portals at the doorway can be correct if the tunnel is its own leaf.
- Solid wall thickness is what shrinks portals to the doorway. A thin wall would leave a full wall sheet.
