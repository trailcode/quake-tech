# `bsp/compile_node` (`quake-tech-lib/include/bsp/compile_node.h`, `quake-tech-lib/src/compile_node.cpp`; lesson 04 keeps `bsp_compile_node.*`)

Solid node BSP compiler: a polygon list in, a flat-array tree out. Lesson: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md). Compiler code is CPU-only and has no window or GPU dependency, so it is unit tested directly.

## API

| Member                                 | Purpose                                                                     |
| -------------------------------------- | --------------------------------------------------------------------------- |
| `compile_bsp_node(polygons, options)`  | Build a `Bsp_tree`; the input is not modified                               |
| `Bsp_options::balance_weight`          | Splitter score weight (see below); default 0.5                              |
| `score_splitter(splits, f, b, weight)` | `splits + weight * abs(f - b)`; lower wins                                  |
| `validate_bsp(tree, error)`            | Structural checks (indices, reachability, polygon ownership, planes, stats) |

`Bsp_tree` holds `nodes`, `planes`, `polygons` (after splitting, grouped per node), `root`, and `stats`.

## Storage

- A child link is a node index (`>= 0`) or a sentinel: `c_child_solid` (-1) or `c_child_empty` (-2). There is no null pointer to dereference.
- Nodes are stored in pre-order, so a node precedes its children. Each node owns a contiguous polygon range (`first_polygon`, `polygon_count`).
- Solid-node convention: the front of a node is empty unless a child says otherwise, the back is solid unless a child says otherwise.

## Build rules

- Splitter: greedy with one level of lookahead. Every polygon's plane is a candidate; classification only (nothing is cut while scoring). Ties go to the first polygon.
- Score: `splits + balance_weight * abs(front - back)`. A cut polygon counts on both sides. Weight 0 chases the fewest cuts (deep, lopsided trees); a large weight chases balance (shallow trees, more cuts).
- Polygons on the splitter plane: the same facing stays in the node, the opposite facing goes to the back list. The test world's shared wall (two coplanar quads with opposite normals) relies on this.
- Termination: the splitter always lands in its own node, and splitting never creates a new plane, so each recursion removes a distinct plane.
- Recursion depth equals tree depth; a debug assert (`c_max_depth`) fails loudly on runaway recursion instead of overflowing a small WASM stack.

## Invariants (checked by `validate_bsp`)

- Every node is reachable from the root exactly once.
- Every polygon belongs to exactly one node, lies on that node's plane, and faces the plane's way.
- `polygons_out == polygons_in + split_count` (each cut adds one polygon); total area is unchanged by splitting.
- A tree with N nodes has N + 1 terminators (`empty_terminators + solid_terminators`).

**Splitter scan.** The splitter search scores only the first polygon of each distinct plane (same facing), since duplicates score the same and ties go to the first. Same trees as scoring every polygon, and near-linear on axis-aligned CSG worlds. Lesson 04 and the library share this scan.
