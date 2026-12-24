# 09 - PVS theory

**Outcome:** One-way portals, portal visibility records, anti-penumbra construction, initial visibility, and the flood skeleton (conservative, unclipped). Tutorial: [09-pvs-theory.md](../../docs/tutorials/09-pvs-theory.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 09 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 09-pvs-theory.md
- src/doc/portal_build.md, src/doc/pvs_encode_rle.md

Goal:
- One-way portals:
  - Duplicate portals: owner leaf, neighbor leaf, normal pointing into the neighbor
  - Reverse copy has flipped winding/normal
- Portal visibility record:
  - Points (shared, never mutated while clipping)
  - Plane, neighbor leaf, possible bits, actual bits, count, status
- Bit-set helpers (one bit per leaf)
- build_anti_penumbra(source, target):
  - For each source edge and target vertex, form a plane
  - Keep it only if it cleanly separates source from target
- initial_portal_vis:
  - Only ever rejects (never wrongly accepts)
  - Never mutates master points
- Flood skeleton visiting neighbor leaves (no clipping yet) -> superset of true visibility
- Tests:
  - One-way counts/normals
  - Anti-penumbra planes on a hand-computed pair
  - Initial vis conservative
  - Flood superset of a brute-force ray sampler on tiny worlds
- Module docs updated

Out of scope: clipping to the anti-penumbra, per-leaf output (phase 10).

Stop when native AND WASM Verify pass. Do not start phase 10. Do not git commit/push.
```

## Scope

| In                                      | Out                |
| --------------------------------------- | ------------------ |
| One-way portals, records, anti-penumbra | Recursive clipping |
| Initial vis, flood skeleton             | PVS output / save  |

## Verify

- [ ] `Pvs` tests pass (one-way portals, anti-penumbra planes, conservative initial vis, superset of brute force)
- [ ] Debug overlay of a chosen portal's possible-visible leaves matches on native and WASM

## Freeze

- Portal visibility record layout and the "master points are immutable" rule

## Handoff

Phase 10 adds recursion with clipping and writes the per-leaf PVS.
