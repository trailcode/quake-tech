# 02 - Camera and polygon viewer

**Outcome:** Depth-tested viewer with a fly camera over a hardcoded polygon-soup test world; coordinate convention fixed. Tutorial: [02-camera-polygons.md](../../docs/tutorials/02-camera-polygons.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 02 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 02-camera-polygons.md
- src/doc/plans/bsp-pipeline.md (open decisions: coordinate system, depth range)
- src/doc/architecture.md, src/doc/main.md, src/doc/renderer.md

Goal:
- New folder tuts/02_camera_polygons/ = copy of tuts/01_scaffold/ plus this phase; add pvs_add_tutorial(02_camera_polygons tut02_camera_polygons ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt (no other CMake file). Tests in tuts/02_camera_polygons/tests/ -> tut02_camera_polygons_tests. Drop any test file that is unchanged from an earlier lesson
- Pick and document the up axis + handedness; define GLM_FORCE_DEPTH_ZERO_TO_ONE (per-tutorial DEFS)
- Depth attachment (Depth32Float, TextureBinding) plus offscreen scene color; recreate on resize
- SSAO composite onto the swapchain; Render pane: enable, radius, bias, strength
- Camera:
  - Mouse look, WASD, shift boost, Esc releases
  - Pointer lock works on WASM
- Doom / Quake keyboard:
  - Up/Down move, Left/Right turn (120 deg/s)
  - Alt+Left/Right or , and . strafe
  - PgUp/PgDn look (90 deg/s), End levels pitch
  - Shift = 4x move, 2x turn/look
  - Works without mouse capture whenever ImGui is not typing
  - Summed move input clamped to 1
- Yaw sign:
  - Mouse right must turn right (yaw -= dx * sensitivity in the Z-up, yaw-0-is-+X convention)
  - Unit-test it, plus the arrow / Page / End behavior
- Crosshair:
  - Viewport center while the mouse is captured (ImGui foreground draw list, dark outline + white arms, hidden when released)
  - Every later tutorial with a fly camera keeps it
- geom/polygon:
  - Convex_polygon (vertices, color, Newell normal() and area(); later tutorials use area() to check splits)
- geom/mesh:
  - triangulate_fan
  - build_mesh (vertex, triangle, and edge lists)
- Hardcoded test world:
  - Two rooms + doorway; normals point into the rooms
  - Flat color per polygon
- Vertex layout with position + color; leave room for normal and UV
- Per-pixel headlamp:
  - Point light at the camera: Lambert, squared falloff to a radius, ambient floor
  - No shadows, no tessellation (WebGPU has no geometry stage)
  - Procedural world-space grid (fwidth anti-aliased, axes from the dominant normal axis)
  - Flip the normal on back faces via front_facing
  - Draw_options carries the settings and draw() takes the camera position
- ImGui:
  - Camera pose
  - Wireframe toggle
  - Headlamp and grid controls
  - Polygon count
- Tests (native):
  - Triangulation
  - Camera basis orthonormality
- Update src/doc/ (architecture.md status and module table), README if UI changed

Out of scope: planes/splitting, BSP, portals.

Stop when native AND WASM Verify pass. Do not start phase 03. Do not git commit/push.
```

## Scope

| In                                 | Out                  |
| ---------------------------------- | -------------------- |
| Depth buffer, camera, polygon type | Plane classification |
| Test world + flat-color draw       | Splitting, trees     |

## Verify

Native and WASM commands: see [01-scaffold.md](01-scaffold.md), with `tut02_camera_polygons` in place of `tut01_scaffold` (executable, `_tests`, `.html`).

- [ ] Fly through both rooms; depth correct from every angle (native + WASM)
- [ ] Resize keeps the image correct
- [ ] Arrow keys, PgUp/PgDn, End work; mouse right turns right
- [ ] Headlamp brightens nearby surfaces, grid lines visible, both toggle off
- [ ] SSAO darkens wall-floor contacts; the Render pane toggle turns it off
- [ ] Crosshair visible at the center only while the mouse is captured
- [ ] Back-face culling toggle hides a deliberately flipped polygon
- [ ] `Geometry` / `camera` tests pass; ASCII check clean

## Freeze

- Coordinate system, handedness, and depth range
- `Convex_polygon` shape (vertices, normal) used by every later phase
- Camera never lives in `tut02.cpp`

## Handoff

Phase 03 adds `geom_plane`, classification, and `split_polygon`.
