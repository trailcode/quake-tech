# `bsp_compile_leaf` (`tutorials/06_bsp_leaf_compiler/bsp_compile_leaf.*`)

Solid leaf BSP compiler: a polygon list in, a solid leaf tree out (types in [bsp_leaf_tree.md](bsp_leaf_tree.md)). Lesson: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md). CPU-only, so the tests in `tests/bsp_compile_leaf_test.cpp` (suite `BspLeaf`) run without a window.

## API

| Member                                | Purpose                                                                      |
| ------------------------------------- | ---------------------------------------------------------------------------- |
| `compile_bsp_leaf(polygons, options)` | Build a `Bsp_leaf_tree`; the input is not modified, its used flags are reset |
| `Bsp_leaf_options::balance_weight`    | Splitter score weight, same meaning as the node compiler; default 0.5        |
| `choose_leaf_splitter(polygons, w)`   | Lowest-score unused polygon, or `polygons.size()` when all are used          |
| `validate_bsp_leaf(tree, error)`      | Structural checks (see Invariants)                                           |

`Bsp_leaf_tree::stats` (`Bsp_leaf_stats`) holds `node_count`, `leaf_count`, `polygons_in`, `polygons_out`, `split_count`, `solid_terminators`, and `max_depth`.

## Build rules

- **Splitter.** Greedy, one level of lookahead, as in lesson 04, but only unused polygons are candidates. Ties go to the first candidate.
- **Used flag.** The chosen splitter is marked used before the partition, so its copy in the front list carries the flag. Split pieces inherit the flag (`split_polygon`).
- **Consumed coplanar polygons.** Every polygon on the splitter's plane that faces the same way is also marked used. It is a face of this node's front list, and a node of its own would repeat the same plane. On the test world this takes the node count at balance 0.5 from 23 to 19.
- **Coplanar facing.** Same facing as the splitter goes to the front list. Opposite facing goes to the back list and stays unused, because its front faces the back region and that region needs a leaf for it.
- **Front list with no unused polygon** becomes a leaf. The leaf stores that list (all used) in `tree.polygons`, grouped per leaf.
- **Back list with no unused polygon** becomes solid.
- **Leaves only on fronts.** A node's back is a node or solid.
- **Recursion depth** equals tree depth; `c_max_depth` (4096) is a debug assert against runaway recursion.

## Why the leaves are convex

Every polygon in a leaf is used, so it is a piece of a splitter that the path from the root passed through. The leaf lies in front of each of those planes, so it is the intersection of their front half-spaces, which is convex.

## Invariants (checked by `validate_bsp_leaf`)

- Every node and every leaf is reachable from the root exactly once.
- Leaves only hang off a node's front.
- Every polygon belongs to exactly one leaf, and every leaf polygon is marked used.
- Every leaf is convex: all of its vertices are in front of or on each of its polygons (tolerance 1 mm).
- `polygons_out` equals the stored polygon count, and the counts agree with the arrays.

Total area is kept: every polygon in the test world faces empty space, so no piece is dropped (the tests check this).

## Used by

`tutorials/06_bsp_leaf_compiler/main.cpp` compiles the leaf tree from the same polygons and balance weight as the node tree, then uses it for the leaf view, collision, and the leaf line-of-sight readout.

**Splitter scan (`src/` only).** The splitter search scores only the first polygon of each distinct plane (same facing), since duplicates score the same and ties go to the first. Same trees, near-linear on axis-aligned CSG worlds. The tutorial snapshots keep the plain scan.
