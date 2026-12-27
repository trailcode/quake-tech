# `ui/bsp_tree` (`quake-tech-lib/include/ui/bsp_tree.h`, `quake-tech-lib/src/bsp_tree.cpp`; lesson 04 keeps `ui_bsp_tree.*`)

The "BSP tree" ImGui window: the compiled tree drawn as a diagram, with the camera's path, which nodes face the camera, and hover / pin selection that the viewer turns into a 3D highlight. "BSP tree options" holds Zoom, Compact, Rotate CCW, Unpin, and Solid S annotate. Layout comes from [bsp_layout_2d.md](bsp_layout_2d.md); the per-frame data from [bsp_query.md](bsp_query.md). Lesson: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md). Lessons 05+ and the application include `<ui/bsp_tree.h>`.

## API

| Member                               | Purpose                                                                                                                    |
| ------------------------------------ | -------------------------------------------------------------------------------------------------------------------------- |
| `draw_bsp_tree_window(state, frame)` | Draws the tree window and, when `options_open`, BSP tree options; returns the node to highlight (hover, else pin, else -1) |
| `Bsp_tree_view_state`                | `open`, `options_open`, `zoom`, `compact`, `rotate_ccw`, `pinned_node`, annotate flags; owned by the caller                |
| `Bsp_tree_view_frame`                | Pointers to the tree, layout, camera path, camera terminator, in-view flags, eye                                           |

## Rules

- Call between `ImGui::NewFrame` and `ImGui::Render`. It uses the window draw list and ImGui hit testing only; no textures, no render pass of its own. First-use size is 760x440. The library copy also clamps to 320x200..1100x720 so a saved `<exe>.imgui.ini` cannot cover the 3D view.
- The diagram canvas is an `InvisibleButton` (ImGui's `ChildBg` is transparent, so the 3D view shows through). Hover accepts either `IsItemHovered(RectOnly)` or `IsWindowHovered(RootWindow|ChildWindows|...)` clipped to the child rect: ImGui often keeps `HoveredWindow` on the parent pane over the empty child, so a child-only hover test never fires.
- Node colors: orange ring = on the camera's path; green fill = faces the camera and not frustum-culled (`bsp_nodes_in_view`); yellow ring = the highlight node; cyan ring = in the highlight node's subtree. Terminators are squares: E (empty) green, S (solid) red, orange outline when the camera ends there; yellow outline while hovered.
- **Solid S annotate** (checkboxes in **BSP tree options**): hover a solid terminator to light the **parent node's faces** and/or draw the **solid cell** (intersection of half-spaces along the path to that S, clipped to the world box, via `bsp_path_to_terminator` + `solid_cell_overlay_mesh`). Clicking S/E pins the parent node.
- Click toggles the pin on the clicked node. The caller must reset `pinned_node` to -1 when the tree is rebuilt (node numbers change).
- Because the window is hovered, ImGui reports `WantCaptureMouse`, so clicking a node never captures the mouse for fly mode.
- Sizes follow the font size (HiDPI) and the zoom slider. Node numbers and E/S marks use the loaded DroidSans face, scaled with zoom, so the labels stay inside the glyphs across the 0.4-2.0 slider.
- **Compact** (0.45-1.0, default 0.75) scales slot and row spacing, so edges get shorter. Node radius, terminator size, and labels still follow zoom.
- **Rotate CCW** (default on) turns the laid-out diagram 90 degrees counterclockwise: the root sits on the left, growth goes right, front children go down, and back children go up. Hit testing uses the same mapping. Layout stays abstract `(slot, row)`. Uncheck it to put front children on the left and back children on the right.
- `after_legend` draws extra widgets in **BSP tree options**. Lesson 06+ `tutNN.cpp` / `src/main.cpp` uses it for the **Node geom** / **Portal** radios. `hover_help` points at the hint in the tree window; the radio callback updates it in the same frame.

## Used by

`src/main.cpp` / `tutNN.cpp`: the tint of the highlight node's polygons (yellow) and its subtree's (faint cyan) in the uploaded mesh is done in `tint_highlight_`, only in BSP draw order.

Lesson 04 (`tut04.cpp`) also fills `Bsp_tree_view_frame::picked_node`: the node that owns the face under the mouse in the 3D view ([bsp_pick.md](bsp_pick.md)). The window draws it as a magenta ring and a line of text. It is separate from the highlight: it never changes the hover, the pin, or the returned highlight node, and `src/main.cpp` / `tutNN.cpp` fills it only when the mouse is free and ImGui does not want it, so hovering the tree always wins.

`src/main.cpp` / `tutNN.cpp` also draws the highlight node's splitting plane as a translucent yellow quad (`plane_overlay_mesh`, [render_overlay.md](render_overlay.md)), so the highlight works when the tint does not apply (lesson 05's leaf view, or BSP order off). The picked face gets a pink fill and a white outline in the 3D view from the same pick.

Lesson 06 `tut06.cpp` owns `highlight_kind`: **Node geom** keeps the plane + polygon tint on the solid node tree; **Portal** swaps the diagram to a leaf-tree skeleton (leaf children as empty terminators, no polygons) so hovered node indices match `Portal::node`, and accents that portal in the cyan overlay instead of drawing the yellow plane. Switching the radio clears the pin, because node numbers belong to the other tree.
