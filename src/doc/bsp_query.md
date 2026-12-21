# `bsp_query` (`tutorials/07_portal_generation/bsp_query.*`)

Queries against a compiled solid node tree ([bsp_compile_node.md](bsp_compile_node.md)) and, from lesson 06, against a solid leaf tree ([bsp_leaf_tree.md](bsp_leaf_tree.md)). Each query walks the tree once. Lessons: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md) (node tree) and [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md) (leaf tree).

## API

| Member                                      | Purpose                                                                      |
| ------------------------------------------- | ---------------------------------------------------------------------------- |
| `classify_point_solid(tree, p)`             | True if the point is in solid space                                          |
| `line_of_sight_clear(tree, a, b)`           | True if nothing blocks the segment a -> b                                    |
| `bsp_aabb_overlaps_solid(tree, mins, maxs)` | True if the box overlaps solid or a wall by more than 1 mm; touching is free |
| `bsp_back_to_front(tree, eye, out)`         | Polygon indices (into `tree.polygons`), farthest first, for painter's order  |
| `bsp_find_path(tree, p, path)`              | Nodes a point visits (front or back per step); returns the terminator        |
| `bsp_polygon_owners(tree)`                  | Per polygon in `tree.polygons`, the owning node index                        |
| `bsp_subtree_nodes(tree, node)`             | Per node, 1 for `node` and everything below it                               |
| `bsp_nodes_in_view(tree, vp, eye, out)`     | Per node, 1 if its polygons face the eye and are not frustum-culled          |

Leaf-tree overloads (lesson 06, `Bsp_leaf_tree`):

| Member                                      | Purpose                                                                   |
| ------------------------------------------- | ------------------------------------------------------------------------- |
| `bsp_find_leaf(tree, p)`                    | The leaf that holds the point, or -1 when solid; iterative (no recursion) |
| `classify_point_solid(tree, p)`             | True if the point is in solid space (same answer as the node tree)        |
| `line_of_sight_clear(tree, a, b)`           | True if nothing blocks the segment a -> b (same answer as the node tree)  |
| `bsp_aabb_overlaps_solid(tree, mins, maxs)` | Same box test as the node tree                                            |

## Rules

- A point exactly on a node plane counts as front (the empty side), so a point on a wall is never "inside" it.
- Line of sight is **blocked** when the segment passes through solid space (including starting or ending in it) **or** crosses a node plane inside one of that node's polygons. The test world uses thick walls and closed solids, so solid space alone is enough to block sight through walls; the face-crossing check remains as a harmless extra. A segment that only lies in a wall's plane is not blocked.
- Segment walk: both ends on the front side (or touching the plane) go front, both on the back go back; otherwise cut at the crossing, test the polygons there, then test both halves. All comparisons use `c_plane_epsilon`.
- Painter's order: at each node, emit the far subtree, then the node's polygons, then the near subtree, where near is the eye's side (on the plane counts as front). A later polygon is never hidden behind an earlier one along any ray, so no depth buffer is needed for correct visibility.
- Recursion depth equals tree depth (the tree-viewer helpers are iterative).
- `bsp_find_path` uses the same rule as `classify_point_solid` (on the plane goes front), so its terminator agrees with it.
- `bsp_nodes_in_view` is a viewer aid, not a visibility algorithm: the eye must be strictly on the plane's front side (more than `c_plane_epsilon`), and a polygon counts unless all its vertices are outside the same clip plane (`x < -w`, `x > w`, `y < -w`, `y > w`, `z < 0`, `z > w`; WebGPU depth 0..1). Occlusion is ignored, which is the gap a PVS closes.
- `bsp_aabb_overlaps_solid` is true when the box center is in solid space, or when any world polygon intersects the box by more than 1 mm (separating-axis test). A box that only touches a wall is not overlapping, so collision can slide along that wall.

### Leaf-tree rules (lesson 06)

- Each step checks the child kind before it moves: a node index and a leaf index can be the same number. A leaf is empty space; solid ends the walk with no index.
- A point on a node plane counts as front, as in the node tree.
- A node is only a plane, so a segment is not tested against polygons at a node. When it crosses a node plane it is cut there and each half walks its own subtree. Inside a leaf, the segment is blocked when it crosses one of that leaf's faces inside the face. A segment that only lies in a face's plane, or lies wholly on one side, does not cross it. Each face of the leaf is a wall that the segment cannot pass.
- Edge case: a sample endpoint that lies on a wall plane is a degenerate call. The node tree treats it as front, and the leaf tree sees the touch and reports blocked. The tests skip endpoints within 1 mm of a wall plane.

## Used by

`tutorials/04_bsp_node_compiler/main.cpp` (and later snapshots): painter's draw, the line-of-sight readout, and the viewer helpers that feed `ui_bsp_tree.*` ([ui_bsp_tree.md](ui_bsp_tree.md)). `tutorials/06_bsp_leaf_compiler/main.cpp` adds camera collision (axis-by-axis slide of the standing player box: 5 ft 9 in tall, 0.25 m XY, 0.11 m up, 1.64 m down) and the leaf readouts on the leaf tree; the node tree's readouts stay as the oracle.
