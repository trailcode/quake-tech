# 10 - PVS calculator

**Outcome:** Real, conservative, compressed per-leaf PVS computed from portals and used by the renderer. Tutorial: [10-pvs-calculator.md](../../docs/tutorials/10-pvs-calculator.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 10 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 10-pvs-calculator.md
- src/doc/pvs_calc.md, src/doc/plans/bsp-pipeline.md (in-browser compile decision)

Goal:
- clip_portal_points: polygon-vs-plane clip returning the kept part (copies only)
- clip_to_anti_penumbra: repeated single-plane clip; discard when < 3 points remain
- calc_portal_vis: recursion source portal -> neighbor leaf -> targets filtered by possible bits and by the plane of the opening just crossed -> from the second opening on, clip the target to separators built from (source, pass) in both orders, never from the target itself; the root winding is also clipped to the back of each accepted portal; the clipped target becomes the new pass; mark visible leaves in actual bits
- write_leaf_pvs: per-leaf union of owned portals' actual bits (leaf sees itself), RLE-encoded (phase 05 format)
- render_world v3 uses the real PVS; ImGui shows PVS size, drawn leaves vs total, compile time
- Progress callback and cancel; no pthreads on WASM (single thread; small levels or load a precompiled result)
- Brute-force sampler oracle in tests; PVS must be a superset of sampled visibility
- Module docs and the plan updated (decision on in-browser compile)

Out of scope: frustum culling, save/load, validation.

Stop when native AND WASM Verify pass. Do not start phase 11. Do not git commit/push.
```

## Scope

| In                                       | Out                      |
| ---------------------------------------- | ------------------------ |
| Recursive vis, PVS output, renderer use  | File format, culling     |

## Verify

- [ ] `Pvs` tests pass; PVS is a superset of sampled visibility on the hand-built worlds
- [ ] Drawn-leaf count drops sharply versus the all-ones PVS (native + WASM)
- [ ] Compile time and PVS bytes logged; UI stays responsive during compile

## Freeze

- PVS semantics (conservative; includes self) and the RLE stream per leaf

## Handoff

Phase 11 adds frustum culling, the world file, and geometry validation.
