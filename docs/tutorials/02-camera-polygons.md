# 02 - Camera and polygon viewer

<img src="../images/02-camera-polygons.png" alt="02 - Camera and polygon viewer: a room with a doorway" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut02_camera_polygons.html)

You cannot trust a BSP compiler you cannot look at.

Reference code: `tuts/02_camera_polygons/` (Visual Studio project **tut02_camera_polygons**, tests `tut02_camera_polygons_tests`). It is a snapshot of lesson 01 plus this lesson. File paths below are relative to that folder, so `renderer.cpp` means `tuts/02_camera_polygons/renderer.cpp`.

## Goal

Fly a first-person camera through a hardcoded two-room test world, drawn as depth-tested polygons, on native and WASM. Fix the coordinate system and depth range the rest of the project will use.

## Why

Every later lesson produces geometry you must inspect: split polygons, leaf colors, portals, visible sets. A depth-tested viewer with a fly camera is the debugging tool for the rest of the ladder.

This lesson also makes two decisions that are expensive to change later:

- **Coordinate system.** Quake-style worlds are Z-up. GLM and most WebGPU samples are Y-up. Pick one now.
- **Depth range.** WebGPU clip-space depth runs 0..1, not -1..1 as in OpenGL. A projection built for the wrong range clips geometry or inverts depth, and the bug looks like "the walls are missing."

## You will build

- Z-up, right-handed world coordinates, documented in `geom/polygon.h`
- A depth texture plus an offscreen scene color target, recreated on resize
- SSAO that composites the offscreen scene onto the swapchain, with **Render** pane controls
- `Convex_poly`:
  - Ordered vertices, a color, and a normal
  - Fan triangulation into an index list
  - Edge list for wireframe
- `camera`:
  - Free-mouse Google Earth-style orbit (LMB), pan (RMB), and zoom (wheel / W / S) toward the orbit pivot
  - Double-click enters FPV mouse look and WASD fly
  - Doom / Quake arrow keys (Up / Down move, Left / Right turn, Alt strafes, Page Up / Page Down look, End levels)
  - Shift to go faster; Esc leaves FPV
  - A crosshair marks the view center while the mouse is captured
- `render_sky`:
  - Procedural space sky (stars, nebula, ringed planet, moon, sun)
  - Drawn first in each pass instead of a flat clear color
  - **Render** pane toggle; **Clear** RGB appears only when **Space sky** is off
- `ui_nav_cursor`:
  - Orbit ring or pan cross replaces the OS cursor while a free-mouse drag is active
  - Marker at the orbit pivot
- Panes:
  - **Camera**
  - **Render**
  - **World** (frame time, polygon and triangle counts)
  - Separate windows (View menu)
- A hardcoded test world:
  - Two rooms joined by a doorway
  - Flat-colored per polygon
- A per-pixel headlamp (point light at the camera) and a procedural world-space grid, so depth and scale are readable
- ImGui panel:
  - Camera pose and speed
  - Back-face culling toggle
  - Edge (wireframe) toggle
  - Headlamp, grid, and SSAO controls
  - Polygon and triangle counts
- Unit tests for triangulation and the camera basis

## Prerequisites

- [01-scaffold.md](01-scaffold.md) done: native and WASM both build and show the triangle
- Know the dot and cross product. The normal of a polygon is a cross product, and the camera basis is built from cross products.

## Concepts

### Coordinate system (decided here)

| Property   | Choice                                                                    |
| ---------- | ------------------------------------------------------------------------- |
| Up         | +Z                                                                        |
| Handedness | Right-handed (`glm::lookAtRH`, `glm::perspectiveRH_ZO`)                   |
| Units      | Meters                                                                    |
| Yaw        | Rotation about +Z; yaw 0 looks along +X                                   |
| Pitch      | Rotation about the camera's right axis; clamp to plus or minus 89 degrees |

Record these in `geom/polygon.h` as a comment and in [plans/bsp-pipeline.md](../../src/doc/plans/bsp-pipeline.md). Later lessons assume them.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/02-axes-yaw-dark.png">
  <img src="../images/02-axes-yaw.png" alt="Z-up right-handed axes, with +Z out of the page. Yaw 0 looks along +X, and a larger yaw swings toward +Y, which is the camera's left." width="740">
</picture>

### Depth range

Pass `GLM_FORCE_DEPTH_ZERO_TO_ONE` as a compile definition for this tutorial: in the root `CMakeLists.txt` it is the `DEFS` argument of `pvs_add_tutorial(02_camera_polygons ...)`. It applies to the executable and to the test executable, so every translation unit that includes GLM sees the same value.

With that define, `glm::perspectiveRH_ZO` produces a projection that maps near to 0 and far to 1. Do not use `glm::perspectiveRH_NO` with WebGPU. The plain `glm::perspective` call depends on the same macro, so check which one you are calling.

### Polygons and winding

A `Convex_poly` holds an ordered list of vertices that bound a convex face, plus a normal.

- **Winding:**
  - Vertices run counterclockwise when you look at the face from the side the normal points to
  - Counterclockwise is "front"
- **Normal:**
  - Newell's method
  - The normal is a sum over all edges: `n.x += (a.y - b.y) * (a.z + b.z)` and the cyclic equivalents
  - Its direction is the polygon normal and does not depend on which vertex comes first, so a polygon whose first three vertices are collinear still works
  - Its length is twice the polygon area, so `area()` is half that length
  - Evaluate the sum relative to the centroid so walls far from the origin keep an accurate normal
- **Name:**
  - The type is `Convex_poly`, not `Polygon`
  - `windows.h` (included by `tut02.cpp` on Windows) declares a GDI function named `Polygon`, and the name clashes
- **Inward normals:**
  - In this test world every normal points **into** the room it bounds, so you see the faces from inside the empty space
  - This matches the compiler's rule that a front face always has empty space in front of it (see the legal geometry note in lesson 11)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/02-test-world-dark.png">
  <img src="../images/02-test-world.png" alt="Top-down test world: room A from x 0 to 6, a 0.25 m shared wall, a 1 m doorway, and room B. Each wall normal points into the empty room." width="740">
</picture>

Fan triangulation of an n-vertex convex polygon gives `n - 2` triangles: `(0, i, i+1)` for `i` from 1 to `n-2`. Winding is preserved because the fan uses the original vertex order.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/02-convex-poly-dark.png">
  <img src="../images/02-convex-poly.png" alt="Convex_poly: counterclockwise front winding, normal out of the page, and fan triangles (0,1,2), (0,2,3), and (0,3,4)" width="740">
</picture>

### Back-face culling as a bug detector

The render pipeline culls back faces: triangles whose winding looks clockwise from the camera are not drawn. If a polygon is wound the wrong way, it vanishes from one side of the room and looks correct from the other. A missing wall is therefore almost always a winding or normal mistake, not a depth bug.

### Depth buffer in WebGPU

- Create a `Depth32Float` texture the same size as the surface, with `RenderAttachment | TextureBinding` usage, a DepthOnly view of it, and a matching offscreen color texture. SSAO samples that depth.
- Recreate it in `resize_surface_` (release the old texture and view first). Remember that the surface configure call and the depth texture must agree on size.
- The render pipeline's depth state uses compare function `Less` with depth writes on.
- The render pass clears depth to `1.0` each frame and stores it.

Exact field names and types for the depth structs depend on the `webgpu.h` that CMake fetched for this build. Look at that header before you write the descriptors; do not copy field names from older samples.

### Camera

Store position, yaw, and pitch. Build the basis each frame:

```cpp
forward = (cos(pitch) * cos(yaw), cos(pitch) * sin(yaw), sin(pitch))
right   = normalize(cross(forward, worldUp))
worldUp = (0, 0, 1)
up      = cross(right, forward)
view    = glm::lookAtRH(eye, eye + forward, up)
proj    = glm::perspectiveRH_ZO(fovy, aspect, near, far)
```

`near` = 0.05 m and `far` = 500 m are good starting values for rooms a few meters across. Because `up` is a cross product of two unit vectors that are perpendicular, the three vectors are orthonormal. Your unit test checks that.

Movement uses `io.DeltaTime` from ImGui so speed is frame-rate independent. Mouse look is `yaw -= dx * sensitivity` and `pitch -= dy * sensitivity` (screen Y grows downward). The yaw sign is easy to get backwards: with Z up and yaw 0 looking along +X, a larger yaw swings toward +Y, which is the camera's **left**, so moving the mouse right must *lower* yaw. A unit test that checks "mouse right turns right" catches this.

**Keyboard like Doom and Quake.** The arrow keys also fly the camera, and they work whenever ImGui is not editing text, with or without mouse capture:

| Key                 | Action                                        |
| ------------------- | --------------------------------------------- |
| Up / Down           | Move forward / back (same as W / S)           |
| Left / Right        | Turn left / right at 120 degrees per second   |
| Alt + Left / Right  | Strafe (Doom); `,` and `.` strafe too (Quake) |
| Page Up / Page Down | Look up / down at 90 degrees per second       |
| End                 | Level the view (pitch 0)                      |
| Shift               | 4x move speed, 2x turn and look rate          |

Add the keyboard state to the camera input (`turn_right`, `look_up_key`, `center_pitch`), keep the rates as camera members, and clamp the summed move input to 1 so WASD plus arrows does not double the speed.

### WebGPU has no wireframe mode

There is no `polygon mode = line` in WebGPU. Wireframe means a second index buffer that lists each polygon's edges, drawn with a line-list pipeline or as a separate draw with the same vertices. The ImGui edge toggle will switch between the two. Build the edge list alongside the triangle list in `geom_polygon`.

### Vertex layout

Each vertex carries position, color, and normal, so the layout is 36 bytes:

```cpp
struct Vertex
{
  glm::vec3 position;
  glm::vec3 color;
  glm::vec3 normal;
};
static_assert(sizeof(Vertex) == 36, "Vertex layout must match the WebGPU attribute offsets");
```

Attribute 0 is position at offset 0, attribute 1 is color at offset 12, attribute 2 is normal at offset 24. Normal is unused by the shader for now, but it is in the buffer so lesson 03 onward does not need a new layout.

### The test world

Two rooms joined by a **thick** shared wall (solid-leaf input: empty in front of every face, solid behind). Coordinates in meters:

| Region  | Extent                          | Notes                               |
| ------- | ------------------------------- | ----------------------------------- |
| Room A  | x 0..6, y 0..6, z 0..3          | empty cavity, inward normals        |
| Wall    | x 6..6.25                       | solid except the doorway tunnel     |
| Room B  | x 6.25..12.25, y 0..6, z 0..3   | empty cavity, inward normals        |
| Doorway | x 6..6.25, y 2.5..3.5, z 0..2.2 | empty tunnel (floor, jambs, soffit) |

Lesson 04 adds two closed solid pillars in room B, yawed about Z (~40 deg and ~-50 deg), six faces each with normals into empty.

Base doorway world: 20 polygons. Full test world with pillars: 32 polygons (64 triangles).

## Steps

### 1. Record the coordinate convention

Write the table from the Concepts section into `geom/polygon.h` as a comment. Add the same sentence to `src/doc/plans/bsp-pipeline.md` under "Coordinate system", marked decided. Keep the file ASCII-only.

### 2. Define the depth range

Add `GLM_FORCE_DEPTH_ZERO_TO_ONE` to the `DEFS` of the tutorial in `CMakeLists.txt` (lesson 01 has no such define). Re-run `cmake -S . -B build ...` and confirm it appears in the native and WASM builds.

### 3. Write `Convex_poly` with a test first

In `geom/polygon.h` / `.cpp`:

- `Convex_poly` with `std::vector<glm::vec3> vertices`, a `glm::vec3 normal()` accessor, and `float area() const`. Both use Newell's method. `area()` is not used in this lesson; later tutorials use it to check that a split keeps the original area.

In `geom/mesh.h` / `.cpp`:

- `triangulate_fan(vertex_count)` that returns indices `(0, i, i+1)`
- `build_mesh(polygons)` that flattens polygons into one vertex list, one triangle index list, and one edge index list

Write these tests first in `tests/geom_polygon_test.cpp`:

- A quad gives 2 triangles; a pentagon gives 3
- The triangle normals (from the cross product of each triangle) dot the polygon normal are all positive
- A quad wound the wrong way gives a normal that points the other way
- A polygon whose first three vertices are collinear still gets the right normal and area

Run `tut02_camera_polygons_tests`. The tests should fail, then pass once you write the code.

### 4. Add the depth texture

1. Add a depth texture and view to `Renderer` or to a small `Render_targets` struct in `tut02.cpp` (keep GPU objects on the render thread). Also create an offscreen scene color target the same size as the surface.
2. Create them after the surface is configured, and recreate them in `resize_surface_`. Depth needs `TextureBinding` so SSAO can sample it.
3. Draw the scene into the offscreen color target, pass the depth view into the render pass descriptor, clearing to `1.0`. Then composite onto the swapchain, applying SSAO when it is enabled.
4. Update the render pipeline with a depth state using `Less` and depth writes on.

Run the native build. The old triangle now sits at z = 0 and should still show, which proves the depth attachment did not break the pass.

### 5. Build the test world

Add `build_test_world()` returning a `Convex_polys` built from the room table above. Keep it in its own file (`src/world_test.cpp`); the BSP lessons will later replace it with generated input, and it should not live in `tut02.cpp`.

Build it with a helper per box face: give the helper the four corners in order and the intended normal side, and have it reject a polygon whose computed normal disagrees with the intended one. That catches winding mistakes at build time instead of on screen.

### 6. Draw the world

1. Triangulate every polygon into one vertex buffer and one index buffer. Color each polygon with a distinct flat color so you can tell faces apart.
2. Replace the triangle draw in `Renderer::draw` with the indexed draw. Keep the triangle path only if you want the smoke test to remain visible; it is not needed after this lesson.
3. Set the pipeline cull mode to back-face culling.

Look at the room from the doorway. You should see both rooms and the doorway with correct depth. If a wall is missing from one side, check that polygon's winding first.

### 7. Build the camera

Create `src/camera.h` / `.cpp` with position, yaw, pitch, and:

- `void update(float dt, const Input& input)`: apply WASD and Shift (for 4x speed) along `forward` and `right`, with `up` as the Z axis for vertical movement only if you add Space and Ctrl
- `glm::mat4 view() const`
- `glm::mat4 projection(float aspect) const`

Then in `tut02.cpp`, feed `io.DeltaTime` and key state into `update` once per frame, and use `view()` and `projection()` for the MVP. Replace the old rotation slider in the **pvs** panel with the camera pose readout.

Unit-test `camera`:

- For several yaw and pitch values, `right`, `up`, and `forward` are unit length and mutually perpendicular within a tolerance
- Pitch clamps at plus and minus 89 degrees
- Mouse right turns right (the old right vector ends up in front of the new forward)
- Right arrow turns right at the key rate (0.5 s gives 60 degrees), Shift doubles it, Page Up / Page Down tilt and clamp, End levels the view

### 8. Mouse capture

- Click in the view (not on an ImGui window) to capture the mouse: `glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED)` on native.
- While ImGui wants the mouse (`io.WantCaptureMouse`), do not route mouse motion to the camera.
- Esc releases the capture. Esc must not also quit the app.
- While captured, draw a **crosshair** at the center of the viewport so you can tell where you are aiming. Use `ImGui::GetForegroundDrawList()` and draw four short arms around the center of `ImGui::GetMainViewport()` with a gap in the middle. Draw each arm twice, a thicker dark line under a thinner white one, so it stays visible against both light and dark polygons. Draw it right before `ImGui::Render()`, and only while captured: when the cursor is free, the OS cursor is the pointer.

On WASM, the same call goes through Emscripten's GLFW port and pointer lock. The click has to happen inside the canvas, and the browser needs a user gesture to grant pointer lock. If pointer lock does not engage on your browser, do not work around it silently: record the failure in the lesson notes and use drag-to-look as the fallback.

### 9. Add the ImGui controls

In the **pvs** panel:

- Camera position and yaw / pitch in degrees (read-only)
- Fly speed slider (meters per second, default 6)
- **Back-face culling** checkbox. This needs a second pipeline or a pipeline rebuild; simplest is two pipelines created at init, selected per frame.
- **Edges** checkbox that switches to the edge index list (see Concepts)
- Polygon count and triangle count

### 10. Light the world: a headlamp and a grid

Flat colors hide both depth and scale. Two small shader changes fix most of that, and neither needs new geometry, textures, or UVs.

- **Headlamp.** A point light at the camera, evaluated **per pixel** in the fragment shader: `ndotl = max(dot(n, to_light / dist), 0)`, a smooth falloff `(1 - dist / radius)^2` clamped to zero at the radius, and an ambient floor so surfaces outside the light are not black. Per-vertex lighting would look wrong on big walls with four vertices; per-pixel lighting needs no tessellation, and WebGPU has no geometry or tessellation stages anyway. There are no shadows: a light at the eye has almost nothing hidden from it.
- **Grid.** Darken thin lines every `grid_spacing_m` using the world position. Pick the two axes perpendicular to the dominant axis of the normal, and anti-alias with `fwidth` so the lines stay crisp at any distance.
- Wiring: the uniform buffer grows from one `mat4x4f` to the matrix plus three `vec4f`, and it becomes visible to the fragment stage. The vertex shader passes the world position and normal through. Add `@builtin(front_facing)` to the fragment shader and flip the normal on back faces so a flipped polygon is still lit as the side you see when culling is off. `draw` now also takes the camera position.
- ImGui: **Headlamp** checkbox with radius, intensity, and ambient sliders; **Grid** checkbox with a spacing slider.

### 11. Check the depth and resize path

- Fly into the doorway and back out. Walls should never draw over each other incorrectly.
- Resize the window repeatedly. The depth texture must follow the surface size, and the console must show no validation errors.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
.\build\Release\tut02_camera_polygons.exe
ctest --test-dir build -C Release --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] Both rooms are visible through the doorway with correct depth from every angle
- [ ] Turning back-face culling off shows the back of each wall; turning it on hides it
- [ ] Resizing keeps the image correct and creates no WebGPU errors
- [ ] Arrow keys fly like Doom or Quake without capturing the mouse; moving the mouse right turns right
- [ ] Walls near the camera are brighter and fade with distance; the grid lines make movement and scale easy to see; both toggle off in the panel
- [ ] SSAO darkens contacts at wall corners and along the floor; turning it off in **Render** removes that darkening
- [ ] `tut02_camera_polygons_tests` passes: triangulation (16 polygons, 32 triangles for the test world), normals, camera basis, pitch clamp
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut02_camera_polygons.html` shows the same room with the same controls
- [ ] Clicking captures the mouse (or drag-to-look works if pointer lock does not) and Esc releases it
- [ ] A crosshair shows at the viewport center while the mouse is captured and disappears when it is released
- [ ] Console shows no WebGPU errors

**Understanding** (answer without looking)

- [ ] Why does `GLM_FORCE_DEPTH_ZERO_TO_ONE` matter for WebGPU and not for OpenGL?
- [ ] Why is the shared wall built twice?
- [ ] A wall is invisible from one room but visible from the other. What is the first thing to check?
- [ ] Why does WebGPU need a separate index list for wireframe?

## Common mistakes

- Forgetting `GLM_FORCE_DEPTH_ZERO_TO_ONE`, or using the `_NO` projection (clipped geometry or inverted depth)
- Not recreating the depth texture on resize, or releasing the old one after creating the new one
- Mixed handedness between the camera basis and the polygon winding (everything looks mirrored)
- Building the shared wall once instead of once per room (one side has no face)
- Winding a polygon clockwise from its intended normal side, then blaming the depth buffer
- Naming the type `Polygon` on Windows: the GDI declaration in `windows.h` breaks the build
- Camera or mesh code in `tut02.cpp` instead of new modules
- Forgetting that ImGui still sees key presses while the camera is also reading them (check `io.WantCaptureKeyboard`)

## Stretch

- Draw each polygon's normal as a short line segment from its centroid. Later lessons reuse this for portals.
- Add a Space / Ctrl pair for vertical fly, using the world up axis.

## Agent shortcut

[agents/reproduce/02-camera-polygons.md](../../agents/reproduce/02-camera-polygons.md)

## Next

[03-bsp-node-theory.md](03-bsp-node-theory.md)
