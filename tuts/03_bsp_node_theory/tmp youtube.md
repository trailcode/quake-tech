# tmp youtube: 03 BSP node theory

Temporary video plan. Not part of the lesson docs.

## New concept

Every polygon lies on a plane, and a plane sorts other polygons into front, back, on the plane, or spanning. Spanning polygons are split. This is one step of the BSP recursion. There is no compiled tree yet.

## On screen

- The lesson 02 viewer and world, plus the split debug view
- **Split plane** pane: **Split world by a plane** (on by default), **Plane of polygon N** with **Polygon N**, **Plane** (X / Y / Z / 35 deg on all axes) with **Offset (m)**, **Flip plane**
- Count line: `front N  back N  on N  (N split)`, and the hint "blue = front, orange = back, white = on the plane"
- Optional: the paper floor plan from the lesson, split by hand

## Shot list

1. Start `.\build\Release\tut03_bsp_node_theory.exe`. The camera starts zoomed out on both rooms. The split view starts on: Plane X, offset 3, with a green unfilled wireframe through the cut.
2. Orbit so room A is easy to see. Room A is cut at x = 3, blue in front and orange behind. Read the counts: 15 front, 5 back, 0 on, 4 split.
3. Drag **Offset (m)** slowly so the cut moves through the room and the counts change.
4. Switch **Plane** to Y, then Z, then **35 deg on all axes**, and show the tilted cut.
5. Toggle **Flip plane**: blue and orange swap.
6. Set **Plane** X and move **Offset (m)** to 6, the shared wall. Pieces on that wall show white (on the plane).
7. Turn on **Plane of polygon N** and step **Polygon N** so a wall's own plane becomes the splitter.
8. Turn **Split world by a plane** off to show the original world colors.
9. If recorded, hold the hand-drawn floor plan next to the X = 3 view.
10. Repeat the X = 3 shot in `tut03_bsp_node_theory.html`.

## New compared with 02

Lesson 02 only drew the polygons. This lesson classifies and cuts them against a plane and tints each piece by its side.

## Setup

- Native: `.\build\Release\tut03_bsp_node_theory.exe`
- WASM: `http://localhost:8000/tut03_bsp_node_theory.html`
- World: the two-room test world from lesson 02

## Could confuse viewers

- The split view looks like a compiled tree, but it is one cut by one plane. Say that the tree comes in lesson 04.
- The split plane is a green unfilled wireframe, larger than the rooms, so the cut is visible from outside.
- `build-em` has no `tut03_bsp_node_theory.html` right now, so build it before the browser shot.
