# Plan: CSG clipper (lessons 12-13)

Status: **done through lesson 13**. Lesson 12 froze the rules and fixtures; lesson 13 implements `csg_brush` / `csg_clip` and the scripted rooms world.

## Intent

Build worlds from convex brushes with union, intersection, and difference. The clipper emits a polygon list with empty on the front of every face, ready for the leaf compiler.

## Frozen rules (lesson 12)

| Topic                    | Choice                                                                                                                                             |
| ------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------- |
| Brush                    | Convex solid: intersection of half-spaces. Ordinary solid brushes only (no liquids, clip, triggers, hints).                                        |
| Facing                   | Face normal points into empty space. Winding is counterclockwise seen from the front.                                                              |
| Union                    | Keep A fragments outside B and B fragments outside A.                                                                                              |
| Intersection             | Keep A fragments inside B and B fragments inside A.                                                                                                |
| Difference A-B           | Keep A fragments outside B, plus B fragments inside A with winding and plane flipped.                                                              |
| Same-facing coplanar     | Union and intersection keep A's copy and drop B's duplicate on the overlap. Difference drops both copies.                                          |
| Opposite-facing coplanar | Union drops both (interior wall). Touching volumes have empty intersection. Difference keeps A's face when the solid behind it is still outside B. |
| Doorways                 | Carve with difference so wall volume is solid; portals then shrink to the opening instead of a thin wall sheet.                                    |

Fixtures and independent volume / area checks live in `tutorials/12_csg_theory/` (`csg_fixture`, suite `Csg`). The tut12 viewer uses `csg_shape` plus `csg_clip_convex` (plane clip of convex faces) on a flat floor. Box fixtures stay the volume/area oracle. Lesson 13 replaces the convex clipper with the brush tree clipper and walks the compiled rooms world.

## Clipper API (lesson 13)

Preferred stems: `csg_brush`, `csg_clip`.

- Box brush from min/max (or dimensions), bake any transform into faces, then build the brush tree.
- Push a polygon through the other brush tree; split on spanning; keep or discard by solid vs empty; record deleted polygons so splits are not counted twice.
- `invert_polys` flips winding and facing for difference.
- `copy_tree` so a brush can be reused after a clip.

## Done (lesson 13)

- `csg_brush` / `csg_clip` / `csg_world` in `tutorials/13_csg_brushes/`
- Volumes match lesson-12 box fixtures; scripted rooms validate sealed and round-trip `world_io`
- Viewer walks the compiled CSG rooms world on the lesson 11 path

## Next pass

The application generator in `src/csg_world` uses this brush/clip API (`csg_generate_random_world`).
