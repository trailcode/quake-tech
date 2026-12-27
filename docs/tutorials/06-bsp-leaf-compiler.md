# 06 - BSP leaf compiler

<img src="../images/06-bsp-leaf-compiler.png" alt="06 - BSP leaf compiler: the world drawn leaf by leaf" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut06_bsp_leaf_compiler.html)

## Goal

Compile polygons into a solid leaf BSP tree, query it, and draw it leaf by leaf with WebGPU.

Reference code: `tuts/06_bsp_leaf_compiler/` (Visual Studio project **tut06_bsp_leaf_compiler**, tests `tut06_bsp_leaf_compiler_tests`). It is a snapshot of lesson 05 plus this lesson. File paths below are relative to that folder.

## Why

The leaf tree is the structure the rest of the pipeline uses. Portals are built from its leaves, the PVS has one bit per leaf, and a saved world is its arrays. Leaves are convex, so within one leaf the draw order does not matter: the depth buffer is enough.

## You will build

- `bsp_leaf_tree.h/.cpp` adds `Bsp_leaf_stats` on the tree (nodes, leaves, polygons in and out, splits, solid terminators, depth)
- `bsp_compile_leaf.h/.cpp`:
  - Leaf compiler
  - Splitter choice that skips used polygons
  - `validate_bsp_leaf`
- `used_as_splitter` on `Convex_poly`, from the library polygon. The library `split_polygon` already copies it to both pieces.
- `bsp_query_leaf.h/.cpp`:
  - `bsp_find_leaf`
  - `classify_point_solid`
  - `line_of_sight_clear` on the leaf tree
  - Each one checks the child kind before it moves
  - The lesson 04 **node** oracle comes from `quake-tech-lib` (`#include <bsp/query.h> // lesson 04`)
- `render_world.h/.cpp`:
  - One triangle index range per leaf (`leaf_index_ranges`), using `Index_range` from the library mesh
  - A debug color per leaf (`leaf_debug_color`, `leaf_polygons`)
- `Renderer::draw` takes optional index ranges, so a leaf draws with one call.
- Viewer:
  - **Leaf BSP** pane (View menu): leaf view on by default, with a "Color by leaf" toggle
  - Collision and the leaf line-of-sight readout use the leaf tree
  - The node tree stays as the oracle
  - In the finished application (`src/main.cpp`), **Generate** skips the node compile until you need the oracle (BSP tree geom mode, painter's-order draw, or **Build node oracle**); this lesson's snapshot still compiles both trees like lesson 04
  - **L** (or "Lock render set") freezes the current per-leaf draw ranges and turns collision off until unlocked
  - Native `tut06_bsp_leaf_compiler.imgui.ini` / `tut06_bsp_leaf_compiler.ini` next to the exe
  - Lesson 04 highlights work in both views (overlays after the scene): hover plane, picked-face fill and outline, node ring in the tree
  - In the leaf view the picked face is still a piece of the node tree's polygons, so its edges can differ from the leaf pieces under it
  - **Annotation colors** (View menu) still picks those overlay colors, plus **Highlight glow** for the face outline
- Tests:
  - `BspLeaf.*`:
    - Validity, surface kept, used flags, splitter choice
  - `BspLeafQuery.*`:
    - Agreement with the node tree on random points and segments
    - The leaf that holds a point really contains it
  - `RenderWorld.*`:
    - Ranges tile the index list and reference only their own leaf's vertices
    - Neighbouring leaf colors differ

## Concepts

- **The compile loop:**
  - Each call takes a polygon list and creates a node
  - Pick the lowest-score polygon that is not used yet as the splitter, and mark it used
  - Every polygon on the splitter's plane that faces the same way is marked used too: it becomes a face of this node's front list, and a node of its own would only repeat the plane
  - Then classify all polygons, split the spanning ones (the pieces inherit the used flag), and send coplanar polygons by facing: same facing to the front, opposite facing to the back
- **Leaf or solid:**
  - A front list with no unused polygon is a **leaf**; the leaf stores that list
  - A back list with no unused polygon is **solid**
  - Anything else recurses with a new node
- **Why a leaf is convex:**
  - Every polygon in a leaf is a piece of a splitter that the path from the root passed through
  - The leaf lies in front of each of those planes, and a region in front of every one of its faces is convex
  - The validator checks this directly
- **Leaves only on the front:**
  - A leaf is always on a node's front, and a node's back is a node or solid
  - Empty space is always in front of a face, so the back side never needs a leaf
- **Solid-backed input:**
  - Compile only geometry where each face has empty in front and solid behind (room shells, thick walls, closed boxes)
  - The test world uses a 0.25 m shared wall with a doorway tunnel and two yawed solid pillars in room B
  - That is what makes `classify_point_solid` and later portals agree with the authored solids
- **Choosing a splitter:**
  - The score is the lesson 04 score (`splits + balance_weight * |front - back|`), but only unused polygons are candidates
  - A used polygon is never chosen again, and that is what makes the recursion end
- **Child encoding:**
  - A child link carries its kind (node, leaf, or solid)
  - Traversal checks the kind before it follows the index, because a node index and a leaf index can be the same number
- **Per-leaf draw ranges:**
  - Polygons are stored grouped by leaf, and the mesh is built in that order
  - Each leaf's triangles are then one contiguous run of indices, so a leaf is one draw call
- **The cost of convexity:**
  - The leaf tree has about as many nodes as the node tree, but it splits more: every wall piece has to end up whole inside some leaf
  - Exact counts depend on the splitter weight; check the stats panel rather than memorizing old thin-wall numbers

## Steps

1. Use the lesson 02 polygon from `quake-tech-lib` (`#include <geom/polygon.h> // lesson 02`). `used_as_splitter` is already on that polygon. Use the lesson 03 plane (`#include <geom/plane.h> // lesson 03`); its `split_polygon` already copies the flag to both pieces. Test it first (`GeomPlane.SplitPiecesInheritTheUsedFlag`). This lesson does not keep its own polygon or plane.
2. Write the splitter-choice tests (`BspLeaf.ChooseSplitter*`), then `choose_leaf_splitter`, then the compiler.
3. Write `validate_bsp_leaf` (reachability, leaves on fronts only, polygon ownership, used flags, convexity, stats) and run it on the test world at three balance weights.
4. Add the leaf queries. Test them against the node tree, which is the oracle from lesson 04.
5. Use the lesson 02 mesh from `quake-tech-lib` (`#include <geom/mesh.h> // lesson 02`). `Index_range` is already on that mesh. Add `render_world` (per-leaf ranges, debug colors) and test the ranges. This lesson does not keep its own mesh.
6. Wire the viewer: leaf view, color by leaf, leaf collision, and the leaf readouts.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut06_bsp_leaf_compiler tut06_bsp_leaf_compiler_tests
.\build\Release\tut06_bsp_leaf_compiler.exe
ctest --test-dir build -C Release -R tut06 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut06_bsp_leaf_compiler_tests` passes: `BspLeaf.*`, `BspLeafQuery.*`, `RenderWorld.*`, and `GeomPlane.SplitPiecesInheritTheUsedFlag`
- [ ] The stats panel shows multiple leaves for the two rooms, doorway, and pillars. Leaf split count is higher than the node tree at the same balance weight (convexity costs cuts)
- [ ] The test world draws leaf by leaf. "Color by leaf" gives one color per leaf, and turning it off restores the room colors
- [ ] The lesson 04 highlights work in the leaf view too (the tint alone could not reach it, because it only recolors the node view's mesh): hover a node in the BSP tree window and its splitting plane appears as a yellow translucent quad. Press Esc and point at a wall: the face gets a pink fill and a white outline and its node is ringed in the tree
- [ ] Walking into a wall stops you (collision uses the leaf tree)
- [ ] L locks the current leaf draw ranges (collision off); L again unlocks; the checkbox matches
- [ ] The arrow keys fly and turn, and the crosshair shows while the mouse is captured (cross-phase UX)
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut06_bsp_leaf_compiler.html` builds and shows the same leaf view as native

## Common mistakes

- Forgetting to copy the used flag when a polygon is split. A piece is then chosen as a splitter again, and the recursion may not end.
- Marking an opposite-facing polygon used. Its front faces the back region, so that region is then taken for solid and its wall vanishes. Only same-facing polygons on the splitter's plane are consumed.
- Checking for a leaf after moving onto the index (an index error on solid space). Check the kind first.
- Putting a leaf on a node's back.
- One draw call per polygon. Use the per-leaf ranges.
- Assuming the leaf tree has far fewer nodes. It does not, on this world: it trades splits for convex leaves.

## Stretch

Count the splits each splitter causes on the test world, and find which wall causes the most cuts. Then try choosing among the unused polygons by area instead of by score, and compare the counts.

## Agent shortcut

[agents/reproduce/06-bsp-leaf-compiler.md](../../agents/reproduce/06-bsp-leaf-compiler.md)

## Next

[07-portal-generation.md](07-portal-generation.md)
