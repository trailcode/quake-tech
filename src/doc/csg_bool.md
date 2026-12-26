# `csg/bool` / fixtures (`quake-tech-lib/include/csg/bool.h`, `quake-tech-lib/src/csg_bool.cpp`, `quake-tech-lib/include/csg/clip2d.h`, `quake-tech-lib/src/clip2d.cpp`; lesson 12 keeps `csg_bool.*`, `csg_clip2d.*`, and `csg_fixture.*`)

Lesson 12 CSG theory: boolean rules, coplanar policy, and hand-derived box fixtures. The 3D clipper is lesson 13. CPU-only; tests in `tests/csg_bool_test.cpp` (suite `Csg`). Design: [plans/csg-clipper.md](plans/csg-clipper.md).

## API

| Member                              | Purpose                                                                   |
| ----------------------------------- | ------------------------------------------------------------------------- |
| `csg_solid(op, a, b)`               | Truth table: union OR, intersection AND, difference A AND NOT B           |
| `csg_keep_coplanar_same_facing`     | Union/intersection keep A; difference keeps neither                       |
| `csg_keep_coplanar_opposite_facing` | Union/intersection keep neither; difference keeps A                       |
| `csg_box_faces`                     | Six outward quads                                                         |
| `csg_fixture_fragments`             | Surviving pieces for the corner, aligned, and touching box pairs          |
| `csg_apply` / `csg_union` / ...     | Viewer/test operations: evaluate the boolean rules, then return fragments |
| `csg_result_volume`                 | Inclusion-exclusion volume, independent of the fragment lists             |
| `csg_fragments_volume`              | Divergence-theorem volume of the fragment mesh                            |
| `csg_clip_segment_inside/outside`   | 2D prototype: clip a segment against inward half-planes                   |

Tut12 `tut12.cpp` builds shape faces for Object A and B (`csg_shape`), then runs `csg_clip_convex`. Tut13 uses `csg_clip` to carve the rooms world, then compiles and walks it; see [csg_brush.md](csg_brush.md), [csg_clip.md](csg_clip.md), and [csg_world.md](csg_world.md). Box fixtures in `csg_fixture` remain the volume/area oracle.

## Fixtures

| Pair    | Boxes                                  | Overlap volume |
| ------- | -------------------------------------- | -------------- |
| Corner  | A `[0,2]^3`, B `[1,3]^3`               | 1              |
| Aligned | A `[0,2]^3`, B `[1,3] x [0,2] x [0,2]` | 4              |
| Touch   | A `[0,1]^3`, B `[1,2] x [0,1] x [0,1]` | 0              |

Each kept fragment is checked so a probe in front is empty in the boolean result and a probe behind is solid.

## Used by

Native `Csg` tests and the tut12 viewer (`tut12.cpp`). Lesson 13's clipper is expected to reproduce the same fragments, volumes, and areas.
