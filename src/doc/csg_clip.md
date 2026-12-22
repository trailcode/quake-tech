# `csg_clip` (`src/csg_clip.*`, also `tutorials/13_csg_brushes/csg_clip.*`)

BSP tree clipper for brush CSG (lesson 13). Pushes polygons through another brush's solid-node tree, splits on spanning, keeps or discards by solid vs empty, and applies the lesson-12 coplanar policy. Design: [plans/csg-clipper.md](plans/csg-clipper.md).

## API

| Member                   | Purpose                                                                       |
| ------------------------ | ----------------------------------------------------------------------------- |
| `csg_invert_polys`       | Reverse winding (difference cavity walls)                                     |
| `csg_clip_poly_to_tree`  | Clip one polygon; append kept pieces                                          |
| `csg_clip_polys_to_tree` | Deleted-flag batch: retire inputs, append survivors                           |
| `csg_clip(op, a, b)`     | Union / intersection / difference of two brushes; returns `Csg_fragment` list |

Boolean rules match `csg_bool` and the lesson-12 box fixtures (volume/area oracle in `csg_fixture`).

A polygon coplanar with a node uses the coplanar policy only where it overlaps that node's face polygons. Faces on that plane that face the other way sit behind the node (the compiler pushes opposite-facing polygons back), so the clipper also gathers those (`collect_coplanar_faces_`) and applies the coplanar policy to them. The rest of it (on the plane, outside every such face) continues down the front subtree, so a cavity wall that is flush with part of an earlier cut keeps its remainder. `src/` only; `tutorials/13_csg_brushes/csg_clip.*` stays the lesson snapshot.

## Used by

Tut13 viewer (`main.cpp`), `csg_world`, and `Csg` tests.
