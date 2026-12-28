# 08 - Portal clipping

**Outcome:** Final portals between empty leaves: clipped to ancestors, pushed down the tree, solid fragments discarded, duplicates removed, attached to leaves. Tutorial: [08-portal-clipping.md](../../docs/tutorials/08-portal-clipping.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 08 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 08-portal-clipping.md
- src/doc/portal_build.md, src/doc/geom_plane.md

Goal:
- clip_portal_to_plane:
  - Keep front / keep back
  - Built on split_polygon
- Clip each initial portal by its ancestors:
  - Push fragments down both sides
  - Classify front / back / spanning (split) / on-plane (rule must match the compiler's on-plane rule)
- Discard fragments that end in solid; keep fragments with an empty leaf on both sides
- Remove duplicates:
  - Same plane + vertices within epsilon, either winding
  - Degenerate (< 3 vertices) portals
- Attach each portal to its two leaves:
  - Per-leaf portal counts
  - Connectivity readout in ImGui
- Debug draw of final portals
- Tests:
  - Hand-built worlds with known portal counts (two rooms + thick doorway = door-sized portal(s))
  - None in solid
  - No duplicates
- Module docs updated

Out of scope: one-way portals, visibility.

Stop when native AND WASM Verify pass. Do not start phase 09. Do not git commit/push.
```

## Scope

| In                                   | Out |
| ------------------------------------ | --- |
| Portal clip, dedupe, leaf attachment | PVS |

## Verify

- [ ] `Portals` tests pass (counts, no solid portals, duplicates removed)
- [ ] Every non-solid leaf in the test world has at least one portal
- [ ] Final portals render the same on native and WASM

## Freeze

- Portal list ownership and the on-plane rule shared with the compiler

## Handoff

Phase 09 duplicates portals into one-way portals and starts the PVS calculator.
