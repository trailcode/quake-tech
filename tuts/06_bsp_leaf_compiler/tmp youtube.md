# tmp youtube: 06 BSP leaf compiler

Temporary video plan. Not part of the lesson docs.

## New concept

The solid leaf compiler: every polygon is used as a splitter once, a front list with no unused polygon becomes a convex leaf, and a back list with none is solid. The world is then drawn one leaf at a time, with one color per leaf.

## On screen

- The test world drawn leaf by leaf, colored by leaf
- **pvs** panel: **Draw the leaf tree (one draw per leaf)**, **Color by leaf**, **Balance weight (both trees)**, **Lock render set (L)**
- Stats: **Solid node BSP tree** (nodes, depth, splits) next to **Solid leaf tree** (`Leaves N  nodes N  depth N`, polygons before and after splitting)
- "Camera is in leaf N (empty space)" or "Camera is in SOLID space", `Leaf draw: all N per-leaf ranges`, "Line of sight to target: leaf tree ..."
- **Collide with walls (leaf tree line of sight)**
- **View** menu: **BSP tree**, **Aux view**, **Annotation colors**

## Shot list

1. Start `.\build\Release\tut06_bsp_leaf_compiler.exe`. The leaf view and **Color by leaf** are on by default.
2. Turn **Color by leaf** off and on: one color per leaf versus the room colors. Orbit so the doorway and the pillars' leaves are visible.
3. Compare the node tree and leaf tree stats: the leaf split count is higher at the same balance weight (convex leaves cost cuts).
4. Uncheck **Draw the leaf tree (one draw per leaf)** to show the lesson 04 node view, then turn it back on.
5. Fly around and read "Camera is in leaf N".
6. Press **L** (or tick **Lock render set (L)**): the current leaf ranges freeze and collision turns off. Fly elsewhere with the set unchanged. Press **L** again to unlock.
7. With collision on, walk into a wall: it stops you.
8. Show that the lesson 04 highlights still work: hover a tree node for the yellow plane; Esc and point at a wall for the pink face.
9. Repeat the color-by-leaf shot in `tut06_bsp_leaf_compiler.html`.

## New compared with 05

Lesson 05 defined the leaf tree on paper and in types. This lesson compiles it and draws it, with leaf colors, the camera's leaf, and the lock.

## Setup

- Native: `.\build\Release\tut06_bsp_leaf_compiler.exe`
- WASM: `http://localhost:8000/tut06_bsp_leaf_compiler.html`
- World: the two-room test world with doorway tunnel and two yawed pillars
- Native `tut06_bsp_leaf_compiler.ini` next to the exe remembers **Draw the leaf tree** and **Color by leaf**. Check both are on before recording.

## Could confuse viewers

- Leaf colors are debug colors, not visibility. Nothing is culled yet; every leaf still draws.
- The leaf tree does not have far fewer nodes on this world. It trades splits for convex leaves.
- **L** also turns collision off while locked.
