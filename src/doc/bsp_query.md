# `bsp/query` (runtime vs oracle)

Leaf-tree queries live in **`quake-tech-lib`**: [bsp/query_leaf.md](query_leaf.md) (`#include <bsp/query_leaf.h>`). Use that header alone when you only need camera leaf, collision, or leaf line of sight (no `compile_node.h`).

This page is the **solid node tree** oracle and BSP tree viewer helpers. Lesson 04 keeps `bsp_query.*` for point, segment, and painter queries. Lesson 05 last changes that module by adding `bsp_aabb_overlaps_solid`. Lessons 06+ and the application include `<bsp/query.h>`. Leaf runtime is a separate header, `<bsp/query_leaf.h>`.

## Node API (`<bsp/query.h>`, lesson 05 `bsp_query.h`)

| Member                                  | Purpose                                                       |
| --------------------------------------- | ------------------------------------------------------------- |
| `classify_point_solid(tree, p)`         | Solid vs empty for the node tree                              |
| `line_of_sight_clear(tree, a, b)`       | Segment test (node polygons on plane crossings)               |
| `bsp_aabb_overlaps_solid(tree, box)`    | Player box vs walls (node tree)                               |
| `bsp_back_to_front(tree, eye, out)`     | Painter's polygon order                                       |
| `bsp_find_path(tree, p, path)`          | Nodes visited; works on full node tree or **leaf skeleton**   |
| `bsp_polygon_owners(tree)`              | Owning node per polygon                                       |
| `bsp_subtree_nodes(tree, node)`         | Subtree membership flags                                      |
| `bsp_nodes_in_view(tree, vp, eye, out)` | Frustum-facing nodes (no occlusion); skeleton has no polygons |

## Used by

- Application `src/main.cpp`: lazy node oracle (painter draw, BSP geom mode, pick when built).
- `ui/bsp_tree`: path and in-view flags (`leaf_skeleton` in Portal mode without node compile).
- Lesson 04 keeps the node-only local header without the AABB test. Lesson 05 keeps the local header with `bsp_aabb_overlaps_solid`. Lessons 06+ include `<bsp/query.h>`.

Leaf runtime: [query_leaf.md](query_leaf.md). Lessons: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md), [05-player-collision.md](../../docs/tutorials/05-player-collision.md), [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md).
