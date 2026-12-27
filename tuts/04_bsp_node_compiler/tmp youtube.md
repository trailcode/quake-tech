# tmp youtube: 04 BSP node compiler

Temporary video plan. Not part of the lesson docs.

## New concept

The first working compiler: polygons are split recursively into a solid node BSP tree, with a splitter score that balances cuts against tree balance. The tree gives a back-to-front draw order, solid / empty tests, line of sight, and wall collision.

## On screen

- The test world: two rooms, doorway, and two yawed solid pillars in room B
- **pvs** panel, **Solid node BSP tree** section: **Balance weight**, `Nodes N  depth N  splits N`, `Polygons N -> N after splitting`, `Terminators: N empty, N solid`, **Draw in BSP back-to-front order**, **Depth test**, **Collide with walls (BSP line of sight)**, **Line-of-sight target (m)**, "Camera is in ... space", "Line of sight to target: clear / BLOCKED"
- **View** menu: **BSP tree**, **Aux view**, **Annotation colors**
- **BSP tree** window: tree diagram, orange camera path, green nodes, **Parent faces** / **Solid cell** checkboxes, **Zoom**, **Unpin**
- **Aux view** pane with **Camera frustum**

## Shot list

1. Start `.\build\Release\tut04_bsp_node_compiler.exe`. Show the stats: nodes, depth, splits, terminators.
2. Open **View > BSP tree**. Front children go left, back children go right. The orange path is the camera's walk and ends in an empty square at the start.
3. Move **Balance weight** from 0 to 4 and watch nodes, depth, and splits change.
4. Turn **Draw in BSP back-to-front order** on and **Depth test** off. Fly around both rooms: the image still looks right.
5. Turn the BSP order off, depth test still off: walls draw over nearer walls. Turn both back on.
6. Press Esc, hover a node in the tree: its polygons turn yellow, its subtree faint cyan, and its plane shows as a yellow quad. Click to pin it, fly around, and the tint stays. **Unpin** releases it.
7. With the mouse free, point at a wall: pink fill, white outline, and a magenta ring on its node in the tree.
8. Hover a solid **S** terminator with **Parent faces** and **Solid cell** on.
9. Drag **Line-of-sight target (m)**: start at (9, 3, 1.5), which reads **clear** through the doorway, then lower Y to about 1, which reads **blocked**.
10. With **Collide with walls** on, fly into a wall and slide along it, then through the doorway.
11. Open **View > Aux view**, orbit outside, and turn **Camera frustum** on.
12. Repeat the painter's-order shot in `tut04_bsp_node_compiler.html`.

## New compared with 03

Lesson 03 cut the world by one chosen plane. This lesson builds the whole tree, draws in its order, and uses it for queries, line of sight, and collision. The tree diagram, picking, and the outside Aux view are new.

## Setup

- Native: `.\build\Release\tut04_bsp_node_compiler.exe`
- WASM: `http://localhost:8000/tut04_bsp_node_compiler.html`
- World: the two-room test world with two yawed pillars
- Native `tut04_bsp_node_compiler.ini` next to the exe remembers checkboxes and open panes. Check the defaults before recording.

## Could confuse viewers

- Green tree nodes mean "plausibly visible" (facing the camera and not outside the frustum), not truly visible. Walls behind walls still count.
- The painter's-order point only shows with **Depth test** off.
- The lesson doc's steps mention "crossing walls", but the world and its comments use yawed pillars.
