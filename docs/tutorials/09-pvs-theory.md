# 09 - PVS theory

<img src="../images/09-pvs-theory.png" alt="09 - PVS theory: the four-room hub world" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut09_pvs_theory.html)

## Goal

Understand portal flow and the anti-penumbra, and build the scaffolding of the PVS calculator: one-way portals, initial visibility, and the outer flood.

Reference code: `tuts/09_pvs_theory/` (Visual Studio project **tut09_pvs_theory**, tests `tut09_pvs_theory_tests`). It is a snapshot of lesson 08 plus this lesson. The viewer uses a four-room hub world (`build_four_room_hub_world`): each room has one doorway into a central hub so opposite rooms are occluded.

## Why

A PVS is conservative visibility: leaf *B* is in leaf *A*'s set if **any** line of sight from **any** point in A can reach B through a chain of portals. The anti-penumbra is the geometric tool that tests exactly that.

## You will build

- Portal duplication into **one-way portals**:
  - Owner leaf
  - Neighbor leaf
  - Normal pointing into the neighbor
- A portal record with:
  - Points
  - Plane
  - Neighbor leaf
  - *Possible* visibility bits
  - *Actual* visibility bits
  - A count
  - A status
- `pvs_calc` part 1:
  - `calculate_pvs` driver
  - `initial_portal_vis`
  - Portal flood skeleton
- `build_anti_penumbra(source, target)` returning clip planes
- Tests:
  - Plane selection
  - Hand-checked visibility on tiny worlds

## Concepts

- **Anti-penumbra:**
  - A penumbra is shadow
  - The anti-penumbra is everything that can be seen from one opening through another: picture a bright room whose door is opened, and the light spilling through the doorway in a frustum-like shape
  - Parts of the next rooms outside that shape are invisible from anywhere in the first room
- **Building it from two portals:**
  - For each edge of the *source* portal and each vertex of the *target* portal, form a plane through the edge and the vertex
  - Keep the plane only if it cleanly separates the two portals (source entirely on one side, target entirely on the other)
  - The kept planes bound the visible volume, like a view frustum with no near or far plane

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/09-anti-penumbra-dark.png">
  <img src="../images/09-anti-penumbra.png" alt="The anti-penumbra is the wedge of space one doorway can see through the next doorway. A point past the target and outside that wedge stays hidden from the source room." width="740">
</picture>

- **Source, target, and neighbor:**
  - Looking out of the source portal, the leaf beyond it is always visible
  - Test each portal in that leaf (a target)
  - Anything in front of its plane and inside the anti-penumbra is potentially visible, so recurse into the leaf beyond it with a more tightly clipped source
- **Portal flow:**
  - A portal owned by both leaves invites loops (you pass through it, then back)
  - Instead make portals **one-way**: duplicate each opening, one copy per direction, each owned by one leaf and carrying a neighbor leaf
  - Its normal points into the neighbor; you enter through the back and exit through the front
  - Storage doubles; looping and wasted tests vanish

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/09-one-way-portal-dark.png">
  <img src="../images/09-one-way-portal.png" alt="One portal shared by both leaves lets a walk pass through and come straight back. Each direction gets its own portal, owned by one leaf, with the normal pointing into the neighbor." width="740">
</picture>

- **Visibility bit sets:**
  - Each portal holds one bit per leaf
  - *Possible* bits are the cheap pre-filter (the result of `initial_portal_vis`)
  - *Actual* bits are what the recursion proves
  - A leaf's PVS is the union of the actual bits of all portals it owns
- **Initial visibility.** Quickly reject portal pairs that can never see each other (for example, one is entirely behind the other's plane) so the expensive clipping runs on fewer pairs.
- **Do not mutate the master list:**
  - Clipping works on copies of the vertex lists
  - The originals are shared by every portal's calculation and must stay intact

## Steps

1. Use the lesson 08 portal builder from `quake-tech-lib` (`#include <portal/ops.h> // lesson 07`). This lesson does not keep its own copy. Duplicate portals into one-way portals; test counts and normals.
2. Add the portal visibility record and the bit-set helpers.
3. Implement `build_anti_penumbra`; test with a source/target pair whose planes you can compute by hand.
4. Implement `initial_portal_vis`; test that it only ever rejects, never wrongly accepts.
5. Implement the flood skeleton that visits neighboring leaves (clipping comes in lesson 10).
6. For tiny worlds, compare the skeleton result against a brute-force ray sampler.

## Check yourself

**Native**

- [ ] `Pvs` tests pass: one-way portal duplication, anti-penumbra plane set, initial vis is conservative
- [ ] Without clipping, the flood yields a superset of the brute-force result
- [ ] **Aux view** **Hidden leaves** draws leaves outside the current PVS draw set in one adjustable transparent color (default blue). **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px). It does not draw in the main view

**WASM**

- [ ] the compiler code builds; a debug overlay of a chosen portal's possible-visible leaves matches native

## Common mistakes

- Accepting planes where both portals are on the same side
- Normals of the duplicated portals not flipped for the reverse direction
- Mutating shared portal vertex lists during clipping
- Treating the first result as final: it must be a superset (conservative) at this stage

## Stretch

Visualize the anti-penumbra planes for a chosen pair as translucent quads.

## Agent shortcut

[agents/reproduce/09-pvs-theory.md](../../agents/reproduce/09-pvs-theory.md)

## Next

[10-pvs-calculator.md](10-pvs-calculator.md)
