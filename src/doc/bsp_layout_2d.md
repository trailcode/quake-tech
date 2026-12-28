# `ui/bsp_layout_2d` (`quake-tech-lib/include/ui/bsp_layout_2d.h`, `quake-tech-lib/src/bsp_layout_2d.cpp`; lesson 04 keeps `bsp_layout_2d.*`)

Diagram layout for a solid node tree ([bsp_compile_node.md](bsp_compile_node.md)). Pure math with no ImGui, so it is unit tested. Drawn by [ui_bsp_tree.md](ui_bsp_tree.md). Lesson: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md). Lessons 06+ and the application include `<ui/bsp_layout_2d.h>`.

## API

| Member                     | Purpose                                                |
| -------------------------- | ------------------------------------------------------ |
| `compute_bsp_layout(tree)` | Returns a `Bsp_layout`                                 |
| `Bsp_layout::node_pos`     | Per node `(slot, row)`, indexed like `Bsp_tree::nodes` |
| `Bsp_layout::terminators`  | Left to right: `pos`, `parent`, `is_back`, `solid`     |
| `Bsp_layout::width_slots`  | Slots used, which equals the number of terminators     |
| `Bsp_layout::rows`         | Rows used, terminators included (`max_depth + 1`)      |

## Rules

- Coordinates are abstract grid units; the UI multiplies by a pixel spacing. Compact and Rotate CCW are view transforms in [ui_bsp_tree.md](ui_bsp_tree.md); this layout stays `(slot, row)`.
- Terminators take consecutive slots `0, 1, 2, ...` in the order a front-first walk reaches them, so the front subtree is always left of the back subtree and nothing overlaps.
- A node sits over the midpoint of its two children. Its row is `depth - 1` (root row 0); a terminator is one row below its parent.
- A tree with no geometry is one terminator with `parent == -1`.
- Recursion depth equals tree depth.

## Used by

`ui_bsp_tree.cpp` / `bsp_tree.cpp` and `src/main.cpp` / `tutNN.cpp` (recomputed only when the tree is rebuilt).
