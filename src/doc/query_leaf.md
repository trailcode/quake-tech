# `bsp/query_leaf` (`quake-tech-lib/include/bsp/query_leaf.h`, `quake-tech-lib/src/query_leaf.cpp`; lesson 06 keeps `bsp_query_leaf.*`)

Runtime queries on the **solid leaf tree**: find the camera leaf, slide collision, leaf line of sight, optional leaf back-to-front order. `#include <bsp/query_leaf.h>` only pulls `bsp/leaf_tree.h`, not the node compiler.

| Member                                     | Purpose                                                                   |
| ------------------------------------------ | ------------------------------------------------------------------------- |
| `bsp_find_leaf(tree, p)`                   | Leaf index, or -1 in solid space                                          |
| `classify_point_solid(tree, p)`            | Solid vs empty (matches node oracle when both exist)                      |
| `line_of_sight_clear(tree, a, b)`          | Segment blocked in solid or crossing a leaf face                          |
| `bsp_aabb_overlaps_solid(tree, box)`       | Player AABB vs walls (`slide_move_solid` in `src/main.cpp` / `tutNN.cpp`) |
| `bsp_leaves_back_to_front(tree, eye, out)` | Leaf index painter order (translucent leaf draw)                          |

## Used by

- `src/main.cpp` (every frame in leaf view), `world_validate.cpp`, portal/PVS pipeline inputs.
- `tuts/06_bsp_leaf_compiler` keeps local `bsp_query_leaf.h/.cpp`. Later snapshots and the application include `<bsp/query_leaf.h>`. The node oracle stays `<bsp/query.h>` (`bsp_query.*` last changes in lesson 05).

Lesson: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md). Node oracle: [bsp_query.md](bsp_query.md).