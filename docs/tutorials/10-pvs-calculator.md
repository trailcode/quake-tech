# 10 - PVS calculator

<img src="../images/10-pvs-calculator.png" alt="10 - PVS calculator: the hub world drawn with the calculated PVS" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut10_pvs_calculator.html)

## Goal

Finish the PVS calculation: the recursive per-portal visibility with anti-penumbra clipping, and the per-leaf PVS output (compressed), then render with real data. The viewer uses the same four-room hub world as lesson 09 so drawn-leaf counts drop versus an all-ones PVS.

## Why

This is the stage that replaces the placeholder all-ones PVS with real visibility and makes frame time depend on what can be seen rather than on level size.

## You will build

- `calc_portal_vis`:
  - Recursion from a source portal through neighboring leaves
- `clip_to_anti_penumbra`:
  - Clip a target portal's polygon by the anti-penumbra planes
- `clip_portal_points`:
  - Polygon-vs-plane clip returning the kept part
- `write_leaf_pvs`:
  - Union the actual bits of each leaf's portals
  - RLE-encode (lesson 06)
- `render_world` v3 using the real PVS
- A PVS stats panel and a debug "show visible set from this leaf"
- The **Aux view** pane (from lesson 04):
  - Same PVS leaf set the main camera draws, orbited from outside
  - Green standing player AABB
  - Optional **Camera frustum**
  - **Annotation colors** (View menu) picks overlay RGB, **Frustum fill**, **Frustum wireframe**, **Frustum alpha**, portal accents including **Portal (hover)**, and **Highlight glow**
- A timing readout and a progress callback (this stage is the slow one)
- Tests:
  - Conservative against brute-force sampling on small worlds
  - No leaf sees fewer leaves than a ray sample proves visible

## Concepts

- **The recursion:**
  - Take a source portal
  - The leaf it faces is visible
  - For each portal in that leaf (target), skip any that are not possibly visible and any that lie in the plane of the opening you just crossed (beside it, not beyond it)
  - From the second opening on, clip the target polygon to the separating planes of (source, pass) where *pass* is the opening you just crossed
  - If anything survives, mark that target's leaf visible and recurse with the clipped target as the new pass
  - Stop when nothing survives
- **Separators come from the earlier openings, not the target:**
  - Planes built from a portal and the target itself cannot cut that target, so clipping to them does nothing
  - Build them from the source and the pass, and apply them to the target, in both orders (source, pass, target and pass, source, target) as Quake's `ClipToSeperators` does
  - Without this, a staircase of stacked steps keeps every path alive and the search explodes

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/10-separator-clip-dark.png">
  <img src="../images/10-separator-clip.png" alt="Separator planes are built from the source portal and the pass portal, then applied to the target. Only the piece of the target inside those separators is kept and becomes the next pass." width="740">
</picture>

- **Tightening as you go.** Each recursion also clips the source to the back of the portal it just accepted, so the separators narrow and the search terminates quickly.
- **Polygon clipping:**
  - Clipping against several planes is just repeated single-plane clipping
  - Discard the polygon when it has fewer than three points left
  - Work on copies; the master vertex lists stay untouched
- **Result per leaf:**
  - A leaf can see everything any of its own portals can see (plus itself)
  - Write that as one bit set per leaf and compress it
- **Cost:**
  - The calculation is expensive and grows quickly with portal count
  - Run it offline natively, show progress, and allow cancel
  - In the browser, restrict it to small levels on one thread (no pthreads), or load a precompiled result
- **Conservative is correct:**
  - The PVS may include leaves that turn out not to be visible
  - It must never omit one that is

## Steps

1. Use the lesson 09 test world from `quake-tech-lib` (`#include <world/test.h> // lesson 02`). This lesson does not keep its own copy. Implement polygon-vs-plane clipping with tests.
2. Implement `clip_to_anti_penumbra` on top of it.
3. Implement `calc_portal_vis` with bit-set bookkeeping and the possible-bits filter.
4. Run it for every portal; union into per-leaf sets; encode.
5. Add a brute-force visibility sampler as a test oracle for small worlds.
6. Render with the real PVS; compare drawn-leaf counts to the all-ones PVS.
7. Add progress and cancel; measure on the test world.

## Check yourself

**Native**

- [ ] `Pvs` tests pass: PVS is a superset of sampled visibility for the hand-built worlds
- [ ] Drawn-leaf count drops sharply versus the all-ones PVS in the test world
- [ ] Compile time and PVS size are logged
- [ ] **Aux view** **Hidden leaves** draws leaves outside the current PVS draw set in one adjustable transparent color (default blue). **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px). It does not draw in the main view

**WASM**

- [ ] The same compiled test world renders with the same visible-leaf counts as native
- [ ] Any in-browser compile stays responsive (progress shown) or uses a precompiled file

## Common mistakes

- Freeing or editing master portal points while clipping
- Forgetting to include a leaf in its own set
- Recursing without the possible-bits pre-filter (exponential slowdown)
- Clipping a target to separators built from that same target (a no-op: every path survives)
- Treating a PVS that omits visible leaves as acceptable (visible popping)

## Stretch

Add multithreading on native (one thread per portal batch) and compare with single-threaded results for equality.

## Agent shortcut

[agents/reproduce/10-pvs-calculator.md](../../agents/reproduce/10-pvs-calculator.md)

## Next

[11-culling-io-validation.md](11-culling-io-validation.md)
