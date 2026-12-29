# tmp youtube: 06 BSP leaf compiler

Temporary video plan. Not part of the lesson docs.

## New concept

Leaf trees and solid leaf trees: nodes store only planes, convex empty leaves hold the polygons, and leaves sit only on front sides so solid space needs no leaf. A PVS is one bit set per leaf, and RLE compresses those bit sets. The solid leaf compiler then uses every polygon as a splitter once, a front list with no unused polygon becomes a convex leaf, and a back list with none is solid. The world is drawn one leaf at a time, with one color per leaf.

## On screen

- The test world drawn leaf by leaf, colored by leaf
- **pvs** panel: **Draw the leaf tree (one draw per leaf)**, **Color by leaf**, **Balance weight (both trees)**, **Lock render set (L)**
- Stats: **Solid node BSP tree** (nodes, depth, splits) next to **Solid leaf tree** (`Leaves N  nodes N  depth N`, polygons before and after splitting)
- "Camera is in leaf N (empty space)" or "Camera is in SOLID space", `Leaf draw: all N per-leaf ranges`, "Line of sight to target: leaf tree ..."
- **Collide with walls (leaf tree line of sight)**
- **View** menu: **BSP tree**, **Aux view**, **Annotation colors**
- Source: `bsp_leaf_tree.h` (plane-only node, child kind node / leaf / solid, leaf with polygon range, bounds, PVS row) and `pvs_encode_rle.h/.cpp`
- The test run of `tut06_bsp_leaf_compiler_tests` (`Pvs.*`, `BspLeafTree.*`, `BspLeaf.*`)

## Shot list

1. Start `.\build\Release\tut06_bsp_leaf_compiler.exe`. The leaf view and **Color by leaf** are on by default.
2. Show `bsp_leaf_tree.h`: the plane-only node, the tagged child link, and the leaf with its PVS row.
3. Draw or show the L-shaped room split three ways: node tree, leaf tree, solid leaf tree. Mark which branches end solid.
4. Explain the PVS row: one bit per leaf, bit j means leaf j can be seen from this leaf.
5. Run `ctest --test-dir build -C Release -R tut06 --output-on-failure` and show the `Pvs.*` tests passing.
6. Show the RLE examples from the lesson: an all-zero 10-byte row encodes as `00 0A`; 1000 zeros take four markers (8 bytes).
7. Show a dense row growing (worst case 1.5 times) so RLE is not sold as always smaller.
8. Turn **Color by leaf** off and on: one color per leaf versus the room colors. Orbit so the doorway and the pillars' leaves are visible.
9. Compare the node tree and leaf tree stats: the leaf split count is higher at the same balance weight (convex leaves cost cuts).
10. Uncheck **Draw the leaf tree (one draw per leaf)** to show the lesson 04 node view, then turn it back on.
11. Fly around and read "Camera is in leaf N".
12. Press **L** (or tick **Lock render set (L)**): the current leaf ranges freeze and collision turns off. Fly elsewhere with the set unchanged. Press **L** again to unlock.
13. With collision on, walk into a wall: it stops you.
14. Show that the lesson 04 highlights still work: hover a tree node for the yellow plane; Esc and point at a wall for the pink face.
15. Repeat the color-by-leaf shot in `tut06_bsp_leaf_compiler.html`.

## New compared with 04

Lesson 04 stored polygons in nodes and drew the whole tree. This lesson introduces leaves, the solid leaf rule, the compressed PVS format, the leaf compiler, and the leaf-by-leaf draw.

## Setup

- Native: `.\build\Release\tut06_bsp_leaf_compiler.exe` and `tut06_bsp_leaf_compiler_tests.exe`
- WASM: `http://localhost:8000/tut06_bsp_leaf_compiler.html`
- World: the two-room test world with doorway tunnel and two yawed pillars
- Native `tut06_bsp_leaf_compiler.ini` next to the exe remembers **Draw the leaf tree** and **Color by leaf**. Check both are on before recording.

## Could confuse viewers

- Leaf colors are debug colors, not visibility. Nothing is culled yet; every leaf still draws.
- Do not present the lesson 04 node tree diagram as the leaf tree.
- The leaf tree does not have far fewer nodes on this world. It trades splits for convex leaves.
- RLE is about storage size, not visibility.
- **L** also turns collision off while locked.
