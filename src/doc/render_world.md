# `render_world` (`tuts/07_portal_generation/render_world.*`)

CPU-only helpers that turn a solid leaf tree into per-leaf draw data, and (lesson 07) select which leaves to draw from a PVS. Lessons: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md), [07-portal-generation.md](../../docs/tutorials/07-portal-generation.md). No WebGPU here, so the tests (`tests/render_world_test.cpp`, suite `RenderWorld`, plus `Portals.*` for the PVS selection) run natively. The GPU side stays in [renderer.md](renderer.md).

## API

| Member                                 | Purpose                                                                          |
| -------------------------------------- | -------------------------------------------------------------------------------- |
| `leaf_index_ranges(tree)`              | One `Index_range` (first index, count) per leaf, in leaf order                   |
| `leaf_polygons(tree, color_by_leaf)`   | Copy of `tree.polygons`; with `color_by_leaf`, each leaf is one flat color       |
| `leaf_debug_color(leaf)`               | Color for a leaf number; neighbouring numbers get far-apart hues                 |
| `leaf_ranges_visible(all, pvs, leaf)`  | Ranges for the leaves `leaf` can see; empty when `leaf` is solid or out of range |
| `leaf_ranges_visible_frustum(...)`     | Same, then drop leaves whose AABB is outside the view frustum (lesson 11)        |
| `leaf_ranges_keep_portal_frustum(...)` | Keep camera/PVS leaf or a leaf with a portal that meets the view cone            |
| `hidden_leaf_polygons(...)`            | Polygons of leaves not in the visible range list, all one color                  |

## Layout rule

The mesh is `build_mesh(tree.polygons)`. The leaf tree groups polygons per leaf, and `build_mesh` keeps each polygon's vertices and fan triangles together, so a polygon with `n` vertices contributes `3 * (n - 2)` indices. Each leaf's indices are therefore one contiguous run, and `leaf_index_ranges` returns it. Every polygon needs at least three vertices.

## PVS selection (lesson 07)

`leaf_ranges_visible` takes the full per-leaf range list and a [pvs_set.md](pvs_set.md). It asks `pvs_visible_leaves` for the leaves the camera leaf can see and returns those ranges in ascending leaf order. A negative or out-of-range camera leaf (solid space) returns an empty list, so the viewer draws nothing and does not crash.

## Use

`src/main.cpp` / `tutNN.cpp` uploads the leaf mesh once (and again only when the tree or the color mode changes). Each frame it finds the camera leaf, asks `leaf_ranges_visible` for the PVS subset, and calls `Renderer::draw(..., &visible)`. The leaf view forces the depth test on: the leaves are convex and their faces point into empty space, so the depth buffer alone orders them.

## Direction

Lesson 10 replaces the placeholder PVS with the real calculator; `leaf_ranges_visible` stays the same. Lesson 11 adds `leaf_ranges_visible_frustum` so a leaf must be in the PVS **and** meet the camera frustum ([cull_frustum.md](cull_frustum.md)). `leaf_ranges_keep_portal_frustum` then drops a remaining leaf whose portals all miss the view cone (sides and far; near skipped), except the current camera leaf and the PVS source leaf (the locked leaf when the render set is frozen). Default off (`cull_portal_frustum` in the per-exe `.ini`). This is not a clipped frustum walk through portal chains. Demo notes: [demos.md](../../docs/tutorials/demos.md).
