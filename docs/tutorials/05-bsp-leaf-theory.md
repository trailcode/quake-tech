# 05 - BSP leaf theory

<img src="../images/05-bsp-leaf-theory.png" alt="05 - BSP leaf theory: the world in the overview" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut05_bsp_leaf_theory.html)

## Goal

Understand leaf-based BSP trees, why a **solid leaf** tree is the form a PVS needs, how a PVS is used when drawing, and how its bit sets are compressed.

Reference code: `tuts/05_bsp_leaf_theory/` (Visual Studio project **tut05_bsp_leaf_theory**, tests `tut05_bsp_leaf_theory_tests`). It is a snapshot of lesson 04 plus this lesson. The viewer is unchanged: the new types and the codec are not drawn yet. File paths below are relative to that folder.

## Why

The node tree sorts polygons but still visits the whole level. To make frame time independent of level size you need to draw only what can be seen from where the camera is. That requires convex leaves (the unit of visibility) **and** solid/empty knowledge (to find portals later). The solid leaf tree is the combination of both.

**Input rule (Quake solid faces).** Every polygon must have empty space on its front and solid space on its back. The test world is built that way: room cavities with inward normals, a thick shared wall (doorway tunnel through it), and closed solid pillars yawed off the axes. Zero-thickness double-sided walls are not valid solid-leaf input.

## You will build

- `bsp_leaf_tree.h/.cpp`:
  - `Bsp_leaf_node` stores only a plane (named apart from lesson 04's `Bsp_node` on purpose) and two child links
  - `Bsp_child` is a node, a leaf, or solid, tagged with its kind
  - `Bsp_leaf` holds a polygon range, bounds, and a PVS row
  - `Bsp_leaf_tree` groups them
  - `bsp_leaf_set_bounds` fills a leaf's bounds from its polygons
- `pvs_encode_rle.h/.cpp`:
  - Pack a leaf visibility bit set (one bit per leaf)
  - Encode or decode with zero-run-length compression
  - Byte format in the module page, frozen (phases 09-11 write it to disk)
- Tests:
  - `BspLeafTree.*`:
    - Child kinds, defaults, leaf bounds
  - `Pvs.*`:
    - Round trips, all zeros, all ones, alternating bytes
    - Runs longer than the marker
    - A sparse 1024-leaf row, random rows
    - Corrupt input that must be rejected

## Concepts

- **Leaf tree:**
  - Instead of storing the polygon in the node, store only its **plane**
  - When every polygon in a list is in front of every other (they form a convex hull seen from inside), stop splitting and write the polygons to a **leaf**
  - Far fewer nodes than a node tree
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
  - A node's back is either another node or **solid** (no leaf)
  - That keeps solid space out of memory
  - It matches the input rule: empty is always in front of a face, solid behind
- **Why thickness matters:**
  - If a wall is a single polygon with empty on both sides, the back is not solid and portals/LOS cannot tell a doorway from a wall sheet
  - Thick walls and closed solids fix that (see the test world in `<world/test.h>`)
- **PVS:**
  - A per-leaf bit set: bit *j* says leaf *j* can possibly be seen from leaf *i*
  - Computed offline (lessons 07-10)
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

## Steps

1. Use the lesson 04 node compiler, picker, layout, node queries, and BSP tree window from `quake-tech-lib` (`#include <bsp/compile_node.h> // lesson 04`, `#include <bsp/pick.h> // lesson 04`, `#include <ui/bsp_layout_2d.h> // lesson 04`, `#include <bsp/query.h> // lesson 04`, `#include <ui/bsp_tree.h> // lesson 04`). This lesson does not keep its own copies. Write the node and leaf structures for the solid leaf tree (`bsp_leaf_tree.h/.cpp`): a plane-only node, a child link tagged node / leaf / solid, a leaf with a polygon range, bounds, and a PVS row, and `bsp_leaf_set_bounds`.
2. Write the RLE tests first (`tests/pvs_encode_rle_test.cpp`), then implement `pvs_encode_rle` and `pvs_decode_rle`. Include the adversarial cases: all zeros, runs of 255, 256, and 1000, alternating bytes, and corrupt streams.
3. Decide how the compiler will grow its arrays; record the rule in [plans/bsp-pipeline.md](../../src/doc/plans/bsp-pipeline.md).
4. Hand-compile the "L-shaped room" idea on paper: how many nodes and leaves for node tree vs leaf tree vs solid leaf tree?

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut05_bsp_leaf_theory tut05_bsp_leaf_theory_tests
.\build\Release\tut05_bsp_leaf_theory.exe
ctest --test-dir build -C Release -R tut05 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut05_bsp_leaf_theory_tests` passes: `Pvs.*` (RLE round trips for random and adversarial inputs, corrupt input rejected) and `BspLeafTree.*`, plus the lesson 04 tests this snapshot updates (`BspPick.*` and `RenderOverlay.*` included)
- [ ] `pvs_encode_rle` of an all-zero 10-byte row is the two bytes `00 0A`; 1000 zeros encode as four markers (8 bytes)
- [ ] The viewer still runs and looks like lesson 04 (no change is expected), including the picked face highlight and the node's plane quad
- [ ] Your paper comparison of the three tree types matches what lesson 06 will produce
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut05_bsp_leaf_theory.html` builds and runs with the same view as lesson 04

## Common mistakes

- Choosing a splitter from polygons that were already used (lose termination or accuracy)
- Forgetting that split children inherit the "used" flag
- Run counts that overflow the marker's width (cap runs, emit several)
- Confusing the PVS (which leaves are visible) with the runtime frustum cull (which of those are on screen)
- Comparing a leaf index with a node index: the same number means different things. `Bsp_child` carries the kind, so check it first
- Assuming RLE always shrinks the data. Dense rows can grow (up to 1.5 times)
- Trusting the input of `pvs_decode_rle`: check its return value before using the row

## Stretch

Compare RLE size to a raw bit matrix for a level with many leaves; note where RLE stops paying off.

## Agent shortcut

[agents/reproduce/05-bsp-leaf-theory.md](../../agents/reproduce/05-bsp-leaf-theory.md)

## Next

[06-bsp-leaf-compiler.md](06-bsp-leaf-compiler.md)
