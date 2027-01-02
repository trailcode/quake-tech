# 06 - BSP leaf compiler

<img src="../images/06-bsp-leaf-compiler.png" alt="06 - BSP leaf compiler: the world drawn leaf by leaf" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut06_bsp_leaf_compiler.html)

## Goal

Define the solid leaf tree and the PVS run-length codec, compile polygons into that tree, query it, and draw it leaf by leaf with WebGPU.

Reference code: `tuts/06_bsp_leaf_compiler/` (Visual Studio project **tut06_bsp_leaf_compiler**, tests `tut06_bsp_leaf_compiler_tests`). It is a snapshot of lesson 05 plus this lesson. File paths below are relative to that folder.

## Why

The node tree sorts polygons but still visits the whole level. To make frame time independent of level size you need to draw only what can be seen from where the camera is. That requires convex leaves (the unit of visibility) **and** solid/empty knowledge (to find portals later). The solid leaf tree is the combination of both. This lesson defines those types, compresses a PVS row, compiles the tree, and draws it. Portals and a real PVS come later.

**Input rule (Quake solid faces).** Every polygon must have empty space on its front and solid space on its back. The test world is built that way: room cavities with inward normals, a thick shared wall (doorway tunnel through it), and closed solid pillars yawed off the axes. Zero-thickness double-sided walls are not valid solid-leaf input.

The leaf tree is the structure the rest of the pipeline uses. Portals are built from its leaves, the PVS has one bit per leaf, and a saved world is its arrays. Leaves are convex, so within one leaf the draw order does not matter: the depth buffer is enough.

## You will build

- `bsp_leaf_tree.h/.cpp`:
  - `Bsp_leaf_node` stores only a plane (named apart from lesson 04's `Bsp_node` on purpose) and two child links
  - `Bsp_child` is a node, a leaf, or solid, tagged with its kind
  - `Bsp_leaf` holds a polygon range, bounds, and a PVS row
  - `Bsp_leaf_tree` groups them
  - `bsp_leaf_set_bounds` fills a leaf's bounds from its polygons
  - `Bsp_leaf_stats` on the tree (nodes, leaves, polygons in and out, splits, solid terminators, depth)
- `pvs_encode_rle.h/.cpp`:
  - Pack a leaf visibility bit set (one bit per leaf)
  - Encode or decode with zero-run-length compression
  - Byte format in the module page, frozen (phases 08-10 write it to disk)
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
  - The lesson 05 **node** oracle comes from `quake-tech-lib` (`#include <bsp/query.h> // lesson 05`)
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
  - `BspLeafTree.*`:
    - Child kinds, defaults, leaf bounds
  - `Pvs.*`:
    - Round trips, all zeros, all ones, alternating bytes
    - Runs longer than the marker
    - A sparse 1024-leaf row, random rows
    - Corrupt input that must be rejected
  - `BspLeaf.*`:
    - Validity, surface kept, used flags, splitter choice
  - `BspLeafQuery.*`:
    - Agreement with the node tree on random points and segments
    - The leaf that holds a point really contains it
  - `RenderWorld.*`:
    - Ranges tile the index list and reference only their own leaf's vertices
    - Neighbouring leaf colors differ

## Concepts

- **Leaf tree:**
  - Instead of storing the polygon in the node, store only its **plane**
  - When every polygon in a list is in front of every other (they form a convex hull seen from inside), stop splitting and write the polygons to a **leaf**
  - Far fewer nodes than a node tree would be the plain-leaf ideal; the solid leaf tree below still splits for accuracy
- **What a plain leaf tree loses.** It no longer says whether a region is solid or empty, so line of sight, collision, and later CSG get harder.
- **Solid leaf tree:**
  - Still use *every* polygon as a splitter (so space divides accurately into solid and empty)
  - Store only the plane, and keep the polygon in play: mark it "used as a splitter" and send it down its own front list so it can still be split by other planes
  - Splits inherit that flag from their parent, so a piece is never chosen as a splitter twice
- **On-plane polygons:**
  - Sorted by normal direction
  - Same direction as the splitter goes front
  - Opposite goes back
- **When a front list becomes a leaf:**
  - When every polygon in it has already been used as a splitter, the list is convex and becomes a leaf attached to the front of the current node
  - Otherwise recurse with a new node
- **Leaves only on the front:**
  - A node's back is either another node or **solid**
  - A solid child is only a tag, so solid space has no leaf record
  - It matches the input rule: empty is always in front of a face, solid behind

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/06-solid-leaf-dark.png">
  <img src="../images/06-solid-leaf.png" alt="A convex room is one leaf closed by four wall planes, with the leaf in front and solid behind each plane. An L-shaped room is split by the inner wall's plane: leaf 1 is the front, leaf 0 lies on the back so a later node stores it, and the solid notch has no leaf." width="740">
</picture>

- **Why thickness matters:**
  - If a wall is a single polygon with empty on both sides, the back is not solid and portals/LOS cannot tell a doorway from a wall sheet
  - Thick walls and closed solids fix that (see the test world in `<world/test.h>`)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/06-wall-thickness-dark.png">
  <img src="../images/06-wall-thickness.png" alt="A thin sheet has empty space on both sides, so a doorway and a wall look the same. A thick wall has solid behind each face, and the doorway is a gap through that solid." width="740">
</picture>

- **PVS:**
  - A per-leaf bit set: bit *j* says leaf *j* can possibly be seen from leaf *i*
  - Computed offline (lessons 07-09)
  - At runtime: find the camera's leaf, draw the leaves whose bits are set, use the z-buffer to resolve overlap between them
- **Zero-run-length encoding:**
  - PVS sets are sparse
  - Store non-zero bytes literally and replace a run of zero bytes with a marker plus a count
  - Decoding is one linear pass, so storing the whole PVS costs little memory
  - The byte format:
    - A non-zero byte is copied
    - A zero byte is always followed by a count from 1 to 255, meaning that many zero bytes
    - A run longer than 255 becomes several markers (300 zeros: `00 FF 00 2D`)
    - The row size is known from the leaf count, so no length is stored
  - The decoder refuses corrupt input (a marker with no count, a zero count, too much or too little output) and returns `false`
  - Files are external input, so this is an expected failure, not an assert
  - Worst case: zero and non-zero bytes alternate, and the output is 1.5 times the input
  - RLE pays when the set is sparse, which PVS sets usually are
- **Memory strategy:**
  - Count or grow arrays in chunks (nodes, leaves, planes, polygons) instead of one allocation per node
  - Trade memory against build speed deliberately.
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

1. Use the lesson 04 node compiler, picker, layout, and BSP tree window, plus the lesson 05 node queries and collision, from `quake-tech-lib` (`#include <bsp/compile_node.h> // lesson 04`, `#include <bsp/pick.h> // lesson 04`, `#include <ui/bsp_layout_2d.h> // lesson 04`, `#include <bsp/query.h> // lesson 05`, `#include <ui/bsp_tree.h> // lesson 04`, `#include <view/view_collide.h> // lesson 05`). This lesson does not keep its own copies. Write the node and leaf structures for the solid leaf tree (`bsp_leaf_tree.h/.cpp`): a plane-only node, a child link tagged node / leaf / solid, a leaf with a polygon range, bounds, and a PVS row, and `bsp_leaf_set_bounds`.
2. Write the RLE tests first (`tests/pvs_encode_rle_test.cpp`), then implement `pvs_encode_rle` and `pvs_decode_rle`. Include the adversarial cases: all zeros, runs of 255, 256, and 1000, alternating bytes, and corrupt streams.
3. Decide how the compiler will grow its arrays; record the rule in [plans/bsp-pipeline.md](../../src/doc/plans/bsp-pipeline.md).
4. Hand-compile the "L-shaped room" idea on paper: how many nodes and leaves for node tree vs leaf tree vs solid leaf tree?
5. Use the lesson 02 polygon from `quake-tech-lib` (`#include <geom/polygon.h> // lesson 02`). `used_as_splitter` is already on that polygon. Use the lesson 03 plane (`#include <geom/plane.h> // lesson 03`); its `split_polygon` already copies the flag to both pieces. Test it first (`GeomPlane.SplitPiecesInheritTheUsedFlag`). This lesson does not keep its own polygon or plane.
6. Write the splitter-choice tests (`BspLeaf.ChooseSplitter*`), then `choose_leaf_splitter`, then the compiler.
7. Write `validate_bsp_leaf` (reachability, leaves on fronts only, polygon ownership, used flags, convexity, stats) and run it on the test world at three balance weights.
8. Add the leaf queries. Test them against the node tree, which is the oracle from lesson 04.
9. Use the lesson 02 mesh from `quake-tech-lib` (`#include <geom/mesh.h> // lesson 02`). `Index_range` is already on that mesh. Add `render_world` (per-leaf ranges, debug colors) and test the ranges. This lesson does not keep its own mesh.
10. Wire the viewer: leaf view, color by leaf, leaf collision, and the leaf readouts.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut06_bsp_leaf_compiler tut06_bsp_leaf_compiler_tests
.\build\Release\tut06_bsp_leaf_compiler.exe
ctest --test-dir build -C Release -R tut06 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut06_bsp_leaf_compiler_tests` passes: `Pvs.*` (RLE round trips for random and adversarial inputs, corrupt input rejected), `BspLeafTree.*`, `BspLeaf.*`, `BspLeafQuery.*`, `RenderWorld.*`, and `GeomPlane.SplitPiecesInheritTheUsedFlag`
- [ ] `pvs_encode_rle` of an all-zero 10-byte row is the two bytes `00 0A`; 1000 zeros encode as four markers (8 bytes)
- [ ] The stats panel shows multiple leaves for the two rooms, doorway, and pillars. Leaf split count is higher than the node tree at the same balance weight (convexity costs cuts)
- [ ] Your paper comparison of the three tree types matches the compiled leaf tree
- [ ] The test world draws leaf by leaf. "Color by leaf" gives one color per leaf, and turning it off restores the room colors
- [ ] The lesson 04 highlights work in the leaf view too (the tint alone could not reach it, because it only recolors the node view's mesh): hover a node in the BSP tree window and its splitting plane appears as a yellow translucent quad. Press Esc and point at a wall: the face gets a pink fill and a white outline and its node is ringed in the tree
- [ ] Walking into a wall stops you (collision uses the leaf tree)
- [ ] L locks the current leaf draw ranges (collision off); L again unlocks; the checkbox matches
- [ ] The arrow keys fly and turn, and the crosshair shows while the mouse is captured (cross-phase UX)
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut06_bsp_leaf_compiler.html` builds and shows the same leaf view as native

## Common mistakes

- Choosing a splitter from polygons that were already used (lose termination or accuracy)
- Forgetting that split children inherit the "used" flag
- Run counts that overflow the marker's width (cap runs, emit several)
- Confusing the PVS (which leaves are visible) with the runtime frustum cull (which of those are on screen)
- Comparing a leaf index with a node index: the same number means different things. `Bsp_child` carries the kind, so check it first
- Assuming RLE always shrinks the data. Dense rows can grow (up to 1.5 times)
- Trusting the input of `pvs_decode_rle`: check its return value before using the row
- Forgetting to copy the used flag when a polygon is split. A piece is then chosen as a splitter again, and the recursion may not end.
- Marking an opposite-facing polygon used. Its front faces the back region, so that region is then taken for solid and its wall vanishes. Only same-facing polygons on the splitter's plane are consumed.
- Checking for a leaf after moving onto the index (an index error on solid space). Check the kind first.
- Putting a leaf on a node's back.
- One draw call per polygon. Use the per-leaf ranges.
- Assuming the leaf tree has far fewer nodes. It does not, on this world: it trades splits for convex leaves.

## Stretch

Compare RLE size to a raw bit matrix for a level with many leaves; note where RLE stops paying off. Then count the splits each splitter causes on the test world, and find which wall causes the most cuts. Try choosing among the unused polygons by area instead of by score, and compare the counts.

## Agent shortcut

[agents/reproduce/06-bsp-leaf-compiler.md](../../agents/reproduce/06-bsp-leaf-compiler.md)

## Next

[07-portal-generation.md](07-portal-generation.md)
