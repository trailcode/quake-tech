# 11 - Culling, save/load, and validation

<img src="../images/11-culling-io-validation.png" alt="11 - Culling: a portal outlined in the hub world" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut11_culling_io_validation.html)

## Goal

Cull PVS-visible leaves against the view frustum, save and load the compiled world, and reject levels that would break the compiler.

## Why

The PVS decides what *could* be seen from a leaf; the frustum decides what is *on screen*. Together they cut draw work to a small fraction. Saving the result is what makes offline PVS practical. And the solid leaf tree is strict about its input, so checking geometry early saves hours of confusing compiler failures.

## You will build

- `cull_frustum`:
  - Extract six planes from a view-projection matrix
  - Test an AABB against them
  - Clip a convex polygon against the frustum (`polygon_in_frustum`)
- Per-leaf AABBs:
  - Computed at compile time
  - Draw only leaves that are in the PVS **and** in the frustum
- Optional **Portal frustum cull** (checkbox in **Portals & PVS**):
  - After PVS + AABB, drop a leaf unless it is the camera leaf (or the locked PVS leaf) or at least one of its portals meets the view cone (left/right/bottom/top/far; near skipped so a close doorway still counts)
  - Default off
  - Not recursive portal-clipped frustum walking: a portal can still meet the view behind a wall
  - Demo script: [demos.md](demos.md)
- `world_io`:
  - Versioned binary save/load of planes, nodes, leaves, polygons, AABBs, RLE PVS
- `world_validate`:
  - Illegal-geometry checks
  - Sealed-level checks
  - Readable error messages
- Optional back-to-front draw from the tree for translucent surfaces without relying on a z-buffer
- Tests:
  - Plane extraction
  - AABB cases
  - Round-trip save/load equality
  - Validator on known-bad worlds

## Concepts

- **Frustum planes from the matrix:**
  - Add or subtract rows of the view-projection matrix to get the six clip planes; normalize them
  - WebGPU's 0..1 depth range changes the near plane row compared with OpenGL-style -1..1, so take care
- **AABB vs plane:**
  - Use the box's "positive vertex" for the plane normal
  - If even that is behind the plane, the box is fully outside
  - Boxes that cross a plane are kept (conservative)
- **Portal vs view cone:**
  - Clip the portal polygon against the side and far planes; leftover area means the opening meets the view
  - The near plane is skipped: a doorway closer than near can still show neighbor walls past near
  - A neighbor leaf is only seeable **through** a portal, so if every portal of that leaf misses the view cone, the leaf cannot be on screen through its openings
  - The camera leaf is the exception: you stand inside it and still see its walls when every doorway is off-screen
  - Leaf AABB vs frustum can keep a neighbor whose box clips the frustum while all of that leaf's portals miss the view; the checkbox drops those leaves
  - It does not walk a clipped frustum through a portal chain, so a portal behind a wall can still count if it overlaps the view cone

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/11-portal-view-cone-dark.png">
  <img src="../images/11-portal-view-cone.png" alt="A neighbor leaf draws when its doorway meets the view cone. The neighbor box can still clip the frustum while the doorway misses the view, and portal cull drops that leaf." width="740">
</picture>

- **Save/load:**
  - The tree is flat arrays, so the file is little more than those arrays with a header: magic, version, counts, then data
  - Validate counts and indices on load and fail with a message instead of trusting the file
  - Fix endianness (little)
- **Back-to-front without a z-buffer.** The tree itself gives painter's order; useful for translucent surfaces, which a z-buffer cannot sort.
- **Illegal geometry:**
  - *A front face can never exist in solid space*
  - If some region of space can see both a front face and the back of another face, the compiler cannot decide whether it is solid or empty
  - A slightly oversized top face overhanging a cube is the classic example
  - Build overhangs out of properly closed volumes instead

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/11-illegal-overhang-dark.png">
  <img src="../images/11-illegal-overhang.png" alt="A closed cube is legal because every face looks into empty space. An oversized top face is illegal: beside the cube, empty space can see the overhang's back face." width="740">
</picture>

- **Sealed geometry:**
  - The PVS needs the world bounded by solid space, so empty space cannot flow out infinitely
  - Outdoor-looking scenes are enclosed in a huge room, or a bounding box of inward-facing polygons with a sky texture
  - The same legality rules still apply to the bounding polygons
- **Why editors avoid this.** Carving tools and CSG (lessons 12-13) make illegal geometry hard to produce by accident.

## Steps

1. Implement and test frustum plane extraction for this project's matrix conventions.
2. Implement AABB culling; compute leaf AABBs in the compiler.
3. Combine PVS and frustum in `render_world`; show counts (PVS, after frustum, drawn).
4. Define the file format; write save and load; fuzz the loader with truncated and corrupted files.
5. Add validation: leak detection (flood from the camera leaf must never reach the void), and the "front and back faces see the same space" check where feasible.
6. Add a UI action to save the compiled world and load it back; verify rendering is identical.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut11_culling_io_validation tut11_culling_io_validation_tests
.\build\Release\tut11_culling_io_validation.exe
ctest --test-dir build -C Release -R tut11 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut11_culling_io_validation_tests` passes: `Cull.*`, `WorldIo.*` (including truncated/corrupt rejection), `Validate.*`
- [ ] A saved-then-loaded world renders the same as the freshly compiled one (File -> Save world, then Load world)
- [ ] The panel shows PVS / frustum / portal / drawn counts; turning the camera away from a room drops the frustum count
- [ ] **Portal frustum cull** is off by default (portal count equals frustum count). Turn it on: the camera leaf still draws when you face a wall and every doorway is off-screen; a neighbor whose AABB still meets the frustum but whose portals all miss the view drops, so portal/drawn counts fall. Turning toward that doorway brings the neighbor back if PVS and AABB still keep it. Walk into a doorway until the opening is closer than the near plane: the neighbor room stays drawn. **Active portals** follows the new draw set. Presenter path: [demos.md](demos.md).
- [ ] **Aux view** **Camera frustum** draws the blue additive volume (overlapping faces stack and the volume cuts against walls) plus thin full-green edge lines (~2 px) that match those cull planes. **Annotation colors** **Frustum fill**, **Frustum wireframe**, **Frustum alpha**, and **Camera lines** change that look. Orbit outside and aim the main camera, then uncheck **Camera frustum** to hide it
- [ ] **Aux view** **Active portals** draws openings of leaves the main camera is drawing. With **Portal frustum cull** off: transparent blue fill and screen-space white edges (default 2.5 px, **Edge px** slider). Turning away from a doorway drops that portal if both connecting leaves leave the draw set. Uncheck to hide. It does not draw in the main view
- [ ] With **Portal frustum cull** on, Active portals that meet the view cone (same `polygon_in_frustum` test as the cull: sides and far, near skipped) stay blue with white edges. Active portals that miss the cone (camera-leaf doorways can stay active off-screen) use orange fill and amber edges. Looking at a doorway restores the in-cone colors
- [ ] **Annotation colors** (View menu) includes **Active portal edges**, **Active portals (miss view)**, **Active portal miss edges**, and **Highlight glow**. In-cone edges stay white (not tinted by the blue fill) when you raise **Edge px**. **Highlight glow** blooms the face outline, highlighted portal wires, and Aux active portal edges. **Reset** restores the defaults
- [ ] **Aux view** **Hidden leaves** draws leaves the main camera is not drawing (PVS, frustum, and optional portal frustum cull) in one adjustable transparent color (default blue). Uncheck to hide. **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px) with a separate color. It does not draw in the main view
- [ ] A deliberately unsealed test level is reported with a clear message (`Validate.OpenBoxIsUnsealedAndNamesAPoint`)

**WASM**

- [ ] Loading a preloaded world file renders the same as native; counts match
- [ ] Culling stats match native for the same camera pose (including **Portal frustum cull** on and off)

## Common mistakes

- Using OpenGL's near-plane extraction with WebGPU's 0..1 depth
- Not normalizing the planes (distance tests are wrong)
- Trusting file counts and indices on load
- Reporting a leak without saying where

## Stretch

Draw the leaf AABBs and color them by culled / visible; then add a loading-time "sky box" auto-seal helper.

## Agent shortcut

[agents/reproduce/11-culling-io-validation.md](../../agents/reproduce/11-culling-io-validation.md)

## Next

[12-csg-theory.md](12-csg-theory.md)
