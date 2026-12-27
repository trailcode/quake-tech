# 10 - Culling, save/load, validation

**Outcome:** PVS plus frustum culling, versioned world file save/load, and sealed/legal geometry validation. Tutorial: [10-culling-io-validation.md](../../docs/tutorials/10-culling-io-validation.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 10 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 10-culling-io-validation.md
- src/doc/pvs_calc.md, src/doc/bsp_compile_leaf.md, src/doc/render_world.md

Goal:
- cull_frustum:
  - Six normalized planes from the view-projection matrix (WebGPU 0..1 depth: use the correct near plane)
  - AABB vs frustum with the positive-vertex test
  - Conservative
- Per-leaf AABBs computed at compile time:
  - Draw only leaves in the PVS AND inside the frustum
  - ImGui shows PVS / after-frustum / drawn counts
- Optional **Portal frustum cull** (default off):
  - After PVS+AABB, keep a leaf only if it is the camera leaf (or locked PVS leaf) or some portal of that leaf meets the view cone (`polygon_in_frustum`: sides and far; near skipped so a close doorway still counts)
  - Camera leaf stays when every doorway is off-screen
  - Not a recursive portal-chain clip
  - Persist `cull_portal_frustum` in `tut10_culling_io_validation.ini`
  - Counts: PVS / frustum / portal / drawn
  - When the checkbox is on, Aux **Active portals** color in-cone openings differently from active openings that miss the view cone (`color_active_miss` / `color_active_miss_edge`)
  - Demo: docs/tutorials/demos.md
- world_io:
  - Little-endian versioned binary (magic, version, counts, planes, nodes, leaves, polygons, AABBs, RLE PVS)
  - Load validates counts and indices and returns an error string (never asserts on file contents)
- world_validate:
  - Leak (unsealed) detection with a readable location
  - Illegal-geometry check (a region seeing both front and back faces)
  - Clear messages
- UI to save and load:
  - Native filesystem
  - WASM --preload-file
- Optional: painter's-order draw from the tree for translucent surfaces
- Tests:
  - Plane extraction
  - AABB cases
  - Save/load round trip equality
  - Truncated/corrupt files rejected
  - Validator on known-bad worlds
- Module docs updated; README / data format note

Out of scope: CSG.

Stop when native AND WASM Verify pass. Do not start phase 11. Do not git commit/push.
```

## Scope

| In                                  | Out |
| ----------------------------------- | --- |
| Frustum cull, world file, validator | CSG |

## Verify

- [ ] `Cull`, `WorldIo`, `Validate` tests pass (including corrupt-file rejection)
- [ ] `Cull.Polygon*` : portal-sized quads in front of / behind the camera, a straddling side plane, and a quad closer than near that still meets the view cone
- [ ] `RenderWorld.PortalFrustum*` : camera leaf kept; filter never adds leaves; a pose exists where portal cull drops at least one AABB-kept leaf
- [ ] With **Portal frustum cull** off, portal count equals frustum count and draw matches the AABB path
- [ ] With the checkbox on, facing a wall still draws the camera leaf; a neighbor whose portals miss the view can drop even if its AABB still meets the frustum; looking at that doorway restores it when PVS+AABB still keep it
- [ ] With the checkbox on, putting the camera closer than the near plane to a doorway still draws the neighbor room
- [ ] `RenderOverlay.ActivePortalOverlaySplitsColorsByViewConeWhenFrustumIsSet`: frustum null keeps one color; in-cone vs behind-camera portals split; a closer-than-near portal stays in-cone
- [ ] With **Portal frustum cull** on, Aux Active portals: in-cone openings blue/white; active openings that miss the cone orange/amber. Checkbox off: all active openings blue/white
- [ ] Saved-then-loaded world renders identically to the compiled one (native)
- [ ] Preloaded world file renders the same on WASM with matching counts (portal cull on and off)

## Freeze

- World file format v1 (magic, version, layout)
- Validator error messages are user-facing text

## Handoff

Phase 11 defines CSG logic and fixtures; no new rendering.
