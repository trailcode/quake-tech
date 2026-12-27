# `cull/frustum` (`quake-tech-lib/include/cull/frustum.h`, `quake-tech-lib/src/frustum.cpp`; lesson 10 keeps `cull_frustum.*`)

View-frustum planes and AABB tests. Lesson: [10-culling-io-validation.md](../../docs/tutorials/10-culling-io-validation.md). CPU-only; tests in `tests/cull_frustum_test.cpp` (suite `Cull`).

## API

| Member                             | Purpose                                                                  |
| ---------------------------------- | ------------------------------------------------------------------------ |
| `frustum_planes(view_proj)`        | Six inward unit planes from the renderer's view-projection matrix        |
| `aabb_behind_plane(box, plane)`    | True when the box's positive vertex is strictly behind `plane`           |
| `aabb_in_frustum(box, planes)`     | True unless the box is fully behind any of the six planes (conservative) |
| `polygon_in_frustum(poly, planes)` | True when clipping to sides and far leaves a piece (near skipped)        |

Plane order is `Frustum_plane`: Left, Right, Bottom, Top, Near, Far. Inside is the front of each plane (`signed_distance >= 0`).

## Near plane (WebGPU 0..1)

Clip space is `-w..w` in x/y and `0..w` in z (`GLM_FORCE_DEPTH_ZERO_TO_ONE`, `perspectiveRH_ZO`). Gribb/Hartmann extraction uses `row3 +/- row0/row1` for the sides, **`row2` for near** (not OpenGL's `row3+row2`), and `row3-row2` for far. Planes are then normalized so distance tests are in meters.

## AABB test

The positive vertex is the box corner in the direction of the plane normal. If even that corner is behind the plane, the whole box is outside. Boxes that straddle a plane are kept.

## Polygon test

`polygon_in_frustum` copies the convex polygon and clips it against left, right, bottom, top, and far with `classify_polygon` / `split_polygon`, keeping the front piece. The near plane is skipped: a portal between the eye and near can still open onto geometry past near. Back of a tested plane (or a clip that leaves fewer than three vertices) misses. On-plane counts as a hit. Used by the portal-frustum leaf filter in [render_world.md](render_world.md). Leaf AABB tests still use all six planes, including near.

## Used by

`leaf_ranges_visible_frustum` in [render_world.md](render_world.md). `src/main.cpp` / `tutNN.cpp` builds planes from the same `view_proj` as the scene draw and shows PVS / frustum / portal / drawn counts. **Portal frustum cull** uses `polygon_in_frustum` on each leaf's portals. With that checkbox on, Aux **Active portals** reuse the same test to color openings that meet the view cone differently from active openings that miss it ([render_overlay.md](render_overlay.md)). The Aux-pane **Camera frustum** overlay uses that same matrix via `frustum_overlay_mesh` / `frustum_outline_mesh`.
