# `bsp/query_leaf` (`quake-tech-lib/include/bsp/query_leaf.h`, `quake-tech-lib/src/query_leaf.cpp`)

Runtime queries on the **solid leaf tree**: find the camera leaf, slide collision, leaf line of sight, optional leaf back-to-front order. `#include <bsp/query_leaf.h>` only pulls `bsp/leaf_tree.h`, not the node compiler.

| Member                                      | Purpose                                              |
| ------------------------------------------- | ---------------------------------------------------- |
| `bsp_find_leaf(tree, p)`                    | Leaf index, or -1 in solid space                     |
| `classify_point_solid(tree, p)`             | Solid vs empty (matches node oracle when both exist) |
| `line_of_sight_clear(tree, a, b)`           | Segment blocked in solid or crossing a leaf face     |
| `bsp_aabb_overlaps_solid(tree, mins, maxs)` | Player AABB vs walls (`slide_move_` in `main.cpp`)   |
| `bsp_leaves_back_to_front(tree, eye, out)`  | Leaf index painter order (translucent leaf draw)     |

## Used by

- `src/main.cpp` (every frame in leaf view), `world_validate.cpp`, portal/PVS pipeline inputs.
- Tutorial snapshots **05+** include `<bsp/query_leaf.h>` (runtime walk starts in 06); the node oracle is `<bsp/query.h>` (`bsp_query.*` stays in lesson 04).

Lesson: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md). Node oracle: [bsp_query.md](bsp_query.md).