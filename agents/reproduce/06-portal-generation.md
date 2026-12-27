# 06 - Portal generation

**Outcome:** Camera leaf found per frame, PVS-driven draw with a placeholder PVS, and an initial oversized portal per node. Tutorial: [06-portal-generation.md](../../docs/tutorials/06-portal-generation.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 06 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 06-portal-generation.md
- src/doc/bsp_compile_leaf.md, src/doc/bsp_query.md, src/doc/architecture.md

Goal:
- Camera leaf finder:
  - Iterative (no recursion)
  - Solid means draw nothing, never crash
  - On-plane counts as front
- pvs_set:
  - Container (placeholder: every leaf sees every leaf)
- render_world v2:
  - leaf_ranges_visible draws leaves from the camera leaf's PVS
- portal_build part 1:
  - One initial portal per node
  - A large quad on the node plane (derive axes from the normal, avoid a parallel helper axis)
  - Pad the world AABB 25%, then cover that padded box
  - Winding agrees with the plane normal
  - Portal { polygon, plane, node }
- Debug draw:
  - Initial portals as blue edge frames (Overlay_slot::Portal_edges, screen-space stroke with a soft fringe, default 2 px). Optional fills use Overlay_slot::Portals, lifted 1 cm both ways via overlay_lifted_polygons. Annotation colors Portal edges changes the wire color; Thickness sets the width in pixels or points. Hovering a wall face recolors the initial portal on that plane; Annotation colors Portal (hover) sets that color (default green). Highlight glow blooms that wire, tree/look accents, and the face outline; Glow intensity and Glow radius set the bloom
  - ImGui shows camera leaf id and PVS draws N of M
  - BSP tree Node geom / Portal radios live in tut06.cpp and draw in BSP tree options; the tree window itself stays the lesson 04 diagram
- Tests (suite Portals):
  - Leaf finder vs solid classification
  - Quad lies on plane, covers bounds, normal matches
  - Placeholder PVS
  - Solid camera draws nothing
- Module docs updated (portal_build.md, pvs_set.md, render_world.md, render_overlay.md, architecture, README)

Out of scope: clipping portals to the tree (phase 07), real PVS.

Stop when native AND WASM Verify pass. Do not start phase 07. Do not git commit/push.
```

## Scope

| In                                        | Out             |
| ----------------------------------------- | --------------- |
| Leaf finder, PVS container, initial quads | Portal clipping |

## Verify

- [ ] `Portals` tests pass (large quad, leaf finder)
- [ ] Standing inside a wall draws nothing without crashing (native + WASM)
- [ ] Camera leaf id updates as you fly (native + WASM)

## Freeze

- PVS container interface (consumer: `render_world`; producer: phase 09)
- Portal record type base (extended in phase 08)

## Handoff

Phase 07 clips the initial portals through the tree.
