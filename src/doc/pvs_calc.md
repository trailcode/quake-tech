# `pvs_calc` (`tutorials/10_pvs_calculator/pvs_calc.*`)

PVS calculator for lessons 09-10. Lesson: [10-pvs-calculator.md](../../docs/tutorials/10-pvs-calculator.md). CPU-only; tests in `tests/pvs_calc_test.cpp` (suite `Pvs`).

## API

| Member                                          | Purpose                                                                                                                        |
| ----------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| `Portal_vis`                                    | One-way portal: master `points`, `plane` (normal into neighbor), owner/neighbor leaves, `possible` / `actual` bit rows, status |
| `Pvs_portals`                                   | All one-way portals plus `by_leaf` owner lists                                                                                 |
| `make_one_way_portals(set)`                     | Two directed copies per clipped portal                                                                                         |
| `build_anti_penumbra(source, target)`           | Separating planes from source edges x target vertices                                                                          |
| `clip_portal_points(points, plane, keep_front)` | Polygon-vs-plane clip on a working vertex list (copies only)                                                                   |
| `clip_to_anti_penumbra(points, planes)`         | Repeated front-side clip; false when fewer than 3 points remain                                                                |
| `initial_portal_vis(portals)`                   | Fill `possible` bits (reject-only)                                                                                             |
| `calc_portal_vis(portals, source_index)`        | Recursive clipped flow into one portal's `actual` bits                                                                         |
| `flood_portal_vis_skeleton(portals)`            | Lesson 09 unclipped flood (comparison / tests)                                                                                 |
| `calculate_pvs(portals, progress)`              | initial then `calc_portal_vis` for every portal; optional cancel                                                               |
| `pvs_from_portal_vis(portals, leaf_count)`      | Union per-leaf portal `actual` bits (+ self) into a `Pvs_set`                                                                  |
| `write_leaf_pvs(portals, leaf_count)`           | Same union plus concatenated RLE rows (lesson 05 format)                                                                       |

## Rules

- **One-way.** `leaf_a` is on the front of a clipped portal's plane, `leaf_b` on the back. Owner on the back keeps the plane; owner on the front flips winding and plane so the normal always points into the neighbor.
- **Master points.** `Portal_vis::points` stay untouched for the life of a calculation. Clipping works on copies only.
- **Anti-penumbra.** Source edges x target vertices and target edges x source vertices. Keep a candidate plane only when the source lies entirely on the back (or on) and the target entirely on the front (or on), with at least one target vertex strictly in front.
- **Initial vis.** Always mark the neighbor leaf. When two portals mutually have points in front of each other, mark both of the other portal's owner and neighbor leaves. Reject only when either portal lies entirely behind the other's plane.
- **Recursion.** From a source winding, mark the leaf it faces. For each portal owned by that leaf whose neighbor passes `possible`, clip the target to the opening just crossed. A target with no vertex strictly in front of that opening is beside it, not beyond it, and is skipped. From the second opening on, separators are built from the root winding and the opening just crossed, then applied to the next portal (both orders, as in Quake `ClipToSeperators`). Clipping a portal to separators built from itself does nothing, so a stair of stacked steps would otherwise enumerate every path. The root winding is also clipped to the back of each accepted portal. A per-chain portal stack prevents cycles. Lessons 10-13 use the same separators; only the `might` pruning below is `src/` only.
- **Leaf PVS.** A leaf sees itself and everything any of its owned portals' `actual` bits mark. `write_leaf_pvs` RLE-encodes each row for size stats and later world files.
- **Progress / cancel.** `calculate_pvs` reports portals done/total after each root portal; returning false from the callback stops early.

## Used by

`tutorials/10_pvs_calculator/main.cpp` rebuilds one-way portals after `build_portals`, runs `calculate_pvs` (Esc cancels), stores `write_leaf_pvs` output for the renderer, and shows compile time, raw/RLE sizes, and visible-pair counts. A debug slider can draw a portal's `possible` leaf set.

## Direction

Lesson 11 adds frustum culling ([cull_frustum.md](cull_frustum.md)), world save/load ([world_io.md](world_io.md)), and geometry validation ([world_validate.md](world_validate.md)).

**Portal-chain pruning (`src/` only).** The recursion carries a `might` row: the root portal's `possible` bits intersected with the `possible` row of every portal crossed (as in Quake's `mightsee`). A leaf seen through a chain must be possible from each portal on it, so cyclic hall layouts no longer enumerate every simple path. The tutorial snapshots keep the plain recursion.
