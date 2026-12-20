# 13 - CSG brushes

**Outcome:** Brushes and a BSP tree clipper; a scripted rooms-and-corridors world compiled, portaled, PVS-culled, saved, loaded, and rendered. Tutorial: [13-csg-brushes.md](../../docs/tutorials/13-csg-brushes.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 13 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 13-csg-brushes.md
- The phase 12 design note and fixtures in src/doc/plans/ and tests/
- src/doc/bsp_compile_leaf.md, src/doc/world_io.md, src/doc/world_validate.md

Goal:
- csg_brush: Quake-style convex brush (intersection of half-spaces); transform, world-space bounds, face list, owned BSP tree; box brush from dimensions; bake the transform into faces before building the tree
- csg_clip: tree clipper that pushes polygons through another brush's tree, splits on spanning, keeps/discards fragments by solid vs empty, uses a per-polygon "deleted" record so splits and retirements combine correctly
- Operations: union, intersection, difference; invert_polys (winding + plane) for difference; copy_tree so brushes can be reused
- Extended add-polygon path that records source brush and facing
- Scripted world: rooms and corridors as unions, doors as differences; compile, portal, PVS, save, and load. The viewer is the lesson 11 walk path on that compiled world (not the lesson 12 flat floor)
- ImGui to rebuild the scripted world and show timings
- Tests: result volumes vs phase 12 fixtures, brush reuse, no illegal geometry (validator), save/load round trip
- Module docs, architecture.md status, and plan updated; list open questions for the application

Out of scope: the application itself (defined later), textures/lightmaps.

Stop when native AND WASM Verify pass. Do not git commit/push.
```

## Scope

| In                                      | Out                          |
| --------------------------------------- | ---------------------------- |
| Brushes, clipper, scripted world        | Application, textures        |

## Verify

- [ ] `Csg` tests pass: union / intersection / difference volumes, brush reuse, legal geometry
- [ ] Scripted world passes the validator; the viewer walks the compiled CSG rooms world (native + WASM)
- [ ] Compile timings and PVS size logged

## Freeze

- Brush and clipper API (the application's world generator plugs in here)

## Handoff

The application is defined later; update [architecture.md](../../src/doc/architecture.md) and [plans/bsp-pipeline.md](../../src/doc/plans/bsp-pipeline.md) when it is.
