# 10 - PVS calculator

**Outcome:** Real, conservative, compressed per-leaf PVS computed from portals and used by the renderer. Tutorial: [10-pvs-calculator.md](../../docs/tutorials/10-pvs-calculator.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 10 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 10-pvs-calculator.md
- src/doc/pvs_calc.md, src/doc/plans/bsp-pipeline.md (in-browser compile decision)

Goal:
- clip_portal_points:
  - Polygon-vs-plane clip returning the kept part (copies only)
- clip_to_anti_penumbra:
  - Repeated single-plane clip
  - Discard when < 3 points remain
- calc_portal_vis:
  - Recursion source portal -> neighbor leaf
  - Targets filtered by possible bits and by the plane of the opening just crossed
  - From the second opening on, clip the target to separators built from (source, pass) in both orders, never from the target itself
  - The root winding is also clipped to the back of each accepted portal
  - The clipped target becomes the new pass
  - Mark visible leaves in actual bits
- write_leaf_pvs:
  - Per-leaf union of owned portals' actual bits (leaf sees itself)
  - RLE-encoded (phase 05 format)
- render_world v3:
  - Uses the real PVS
  - ImGui shows PVS size, drawn leaves vs total, compile time
- Progress callback and cancel:
  - No pthreads on WASM (single thread; small levels or load a precompiled result)
- Tests:
  - Brute-force sampler oracle
  - PVS must be a superset of sampled visibility
- Module docs and the plan updated (decision on in-browser compile)

Out of scope: frustum culling, save/load, validation.

Stop when native AND WASM Verify pass. Do not start phase 11. Do not git commit/push.
```

## Scope

| In                                      | Out                  |
| --------------------------------------- | -------------------- |
| Recursive vis, PVS output, renderer use | File format, culling |

## Verify

- [ ] `Pvs` tests pass; PVS is a superset of sampled visibility on the hand-built worlds
- [ ] Drawn-leaf count drops sharply versus the all-ones PVS (native + WASM)
- [ ] Compile time and PVS bytes logged; UI stays responsive during compile

## Freeze

- PVS semantics (conservative; includes self) and the RLE stream per leaf

## Handoff

Phase 11 adds frustum culling, the world file, and geometry validation.
