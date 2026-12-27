# tmp youtube: 05 BSP leaf theory

Temporary video plan. Not part of the lesson docs.

## New concept

Leaf trees and solid leaf trees: nodes store only planes, convex empty leaves hold the polygons, and leaves sit only on front sides so solid space needs no leaf. A PVS is one bit set per leaf, and RLE compresses those bit sets. This lesson is theory and code; the viewer is unchanged from lesson 04.

## On screen

The viewer looks like lesson 04, so the new ideas have to be shown outside it:

- The lesson 04 viewer (`tut05_bsp_leaf_theory.exe`) only to say "same viewer"
- The test run of `tut05_bsp_leaf_theory_tests` (`Pvs.*`, `BspLeafTree.*`)
- Source: `bsp_leaf_tree.h` (plane-only node, child kind node / leaf / solid, leaf with polygon range, bounds, PVS row) and `pvs_encode_rle.h/.cpp`
- The paper comparison of node tree, leaf tree, and solid leaf tree on an L-shaped room

## Shot list

1. Start `.\build\Release\tut05_bsp_leaf_theory.exe` and say plainly that the viewer has not changed since lesson 04.
2. Show `bsp_leaf_tree.h`: the plane-only node, the tagged child link, and the leaf with its PVS row.
3. Draw or show the L-shaped room split three ways: node tree, leaf tree, solid leaf tree. Mark which branches end solid.
4. Explain the PVS row: one bit per leaf, bit j means leaf j can be seen from this leaf.
5. Run `ctest --test-dir build -C Release -R tut05 --output-on-failure` and show the `Pvs.*` tests passing.
6. Show the RLE examples from the lesson: an all-zero 10-byte row encodes as `00 0A`; 1000 zeros take four markers (8 bytes).
7. Show a dense row growing (worst case 1.5 times) so RLE is not sold as always smaller.
8. End by pointing at lesson 06, where the leaf tree is compiled and drawn.

## New compared with 04

Lesson 04 stored polygons in nodes. This lesson introduces leaves, the solid leaf rule, and the compressed PVS format. None of it is drawn yet.

## Setup

- Native: `.\build\Release\tut05_bsp_leaf_theory.exe` and `tut05_bsp_leaf_theory_tests.exe`
- WASM: `http://localhost:8000/tut05_bsp_leaf_theory.html` (same view as lesson 04)
- Native `tut05_bsp_leaf_theory.ini` next to the exe remembers checkboxes and open panes from earlier runs.

## Could confuse viewers

- Viewers will look for new visuals. Say up front that the new work is in the types, the codec, and the tests.
- Do not present the lesson 04 node tree diagram as the leaf tree. The leaf tree is drawn from lesson 06.
- RLE is about storage size, not visibility.
