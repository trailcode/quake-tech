# `csg_brush` (`src/csg_brush.*`, also `tutorials/13_csg_brushes/csg_brush.*`)

Convex brush with an owned solid-node BSP tree (lesson 13). Face normals point into empty. Any transform is baked into face vertices before the tree is compiled.

## API

| Member                 | Purpose                                                                |
| ---------------------- | ---------------------------------------------------------------------- |
| `Csg_brush`            | Transform, world AABB, faces, per-face attrs, owned `Bsp_tree`         |
| `csg_brush_box`        | Axis-aligned box from min/max; optional transform and brush id         |
| `csg_brush_from_faces` | Convex (or closed boundary) face list; bake transform; compile tree    |
| `csg_brush_rebuild`    | Bake transform, drop degenerates, recompute bounds, compile tree       |
| `csg_copy_tree`        | Deep copy so a brush stays reusable after another clip consumes polys  |
| `csg_bounds_overlap`   | AABB rejection before clipping                                         |

## Used by

`csg_clip`, `csg_world`, tut13 viewer, and `Csg` tests.
