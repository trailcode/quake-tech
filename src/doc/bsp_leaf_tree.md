# `bsp/leaf_tree` (`quake-tech-lib/include/bsp/leaf_tree.h`, `quake-tech-lib/src/leaf_tree.cpp`; lessons 05-06 keep `bsp_leaf_tree.*`)

Types for the solid leaf tree: plane-only nodes, child links that say whether they point to a node, a leaf, or solid space, leaves that hold convex polygon batches, and the tree that groups them. Lesson 05 introduced the types; lesson 06 adds the compiler ([bsp_compile_leaf.md](bsp_compile_leaf.md)) and the stats. Lessons: [05-bsp-leaf-theory.md](../../docs/tutorials/05-bsp-leaf-theory.md), [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md). Solid node trees (lesson 04) are in [bsp_compile_node.md](bsp_compile_node.md).

## Types

| Type             | Holds                                                                                  |
| ---------------- | -------------------------------------------------------------------------------------- |
| `Bsp_child_kind` | `node`, `leaf`, or `solid`                                                             |
| `Bsp_child`      | A kind plus an `index` (meaningful for `node` and `leaf` only)                         |
| `Bsp_leaf_node`  | `plane` (index into `planes`), `front` link, `back` link. No polygons                  |
| `Bsp_leaf`       | `first_polygon`, `polygon_count`, `bounds` (`Aabb`), `pvs_row`                         |
| `Bsp_leaf_stats` | Compile counters: nodes, leaves, polygons in and out, splits, solid terminators, depth |
| `Bsp_leaf_tree`  | `nodes`, `planes`, `leaves`, `polygons` (grouped per leaf), `root` link, `stats`       |

Helpers: `bsp_child_node(i)`, `bsp_child_leaf(i)`, `bsp_child_solid()`, and `bsp_leaf_set_bounds(leaf, polygons)`.

## Rules

- **Kind first.** A node index and a leaf index can be the same number. Check `kind` before you follow an index.
- **Leaves on the front.** A node's `front` is a node or a leaf; its `back` is a node or solid. `validate_bsp_leaf` (lesson 06) rejects a leaf on a back.
- **Plane only in the node.** Polygons live in leaves, so the node stores no polygon range.
- **Used flag.** The compiler marks every leaf polygon used (`Convex_polygon::used_as_splitter`). `validate_bsp_leaf` checks it.
- **PVS row.** `pvs_row` is `c_no_pvs_row` (`UINT32_MAX`) until a PVS exists (lessons 07-10 assign it).
- **Bounds.** `bsp_leaf_set_bounds` takes the axis-aligned box of the leaf's own polygon range. A leaf with no polygons gets zero bounds.

## Used by

- `tuts/05_bsp_leaf_theory`: local `bsp_leaf_tree.h/.cpp` (types without stats) and their tests (`tests/bsp_leaf_tree_test.cpp`, suite `BspLeafTree`).
- `tuts/06_bsp_leaf_compiler`: local `bsp_leaf_tree.h/.cpp` with `Bsp_leaf_stats`; the compiler fills the tree, the leaf queries walk it ([query_leaf.md](query_leaf.md)), and `render_world` builds the per-leaf draw ranges ([render_world.md](render_world.md)). Later lessons include `<bsp/leaf_tree.h>`.
