# 04 - BSP node compiler

<img src="../images/04-bsp-node-compiler.png" alt="04 - BSP node compiler: the compiled world in the overview" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut04_bsp_node_compiler.html)

Reference code: `tuts/04_bsp_node_compiler/` (Visual Studio project **tut04_bsp_node_compiler**, tests `tut04_bsp_node_compiler_tests`). It is a snapshot of lesson 03 plus this lesson. File paths below are relative to that folder.

## Goal

Compile a polygon list into a solid node BSP tree, draw it back to front, and use it for line of sight and simple collision.

## Why

This is the first working compiler. Even though the leaf tree (lesson 05) replaces it for PVS, the node tree is the clearest place to learn recursion, splitter choice, and what "solid" means. It is also a good regression oracle: both trees must agree on solid vs empty for any point.

## You will build

- `bsp_compile_node`:
  - Recursive build over front and back polygon lists
- Splitter chooser:
  - Scores candidates by **splits caused** and **balance**
  - Weight is a parameter
- Tree storage:
  - Flat arrays with indices (nodes, planes, polygons)
  - Two sentinels for solid and empty
- `bsp_query`:
  - Classify a point as solid or empty
  - Segment test for line of sight
  - Back-to-front polygon order
- `validate_bsp`:
  - Structural checker the tests (and a debug build) can call
- `bsp_layout_2d` and `ui_bsp_tree`:
  - **BSP tree** window that draws the compiled tree as a diagram
  - **BSP tree options** pane with Zoom, Compact, Rotate CCW, Unpin, and Solid S annotate
  - Camera path through the tree
  - Which nodes face the camera
  - 3D polygons of the node under the mouse
  - Hovering a solid **S** terminator can annotate the parent node's faces and/or the solid cell (UI checkboxes)
- `bsp_pick.h/.cpp`:
  - `bsp_screen_ray` (a screen point to a ray)
  - `bsp_pick_polygon` (the nearest face the ray hits from the front, and the node that owns it)
  - With the mouse free, the face under the cursor gets a translucent pink fill and a white outline in the 3D view
  - The owning node gets a magenta ring in the tree window (a separate mark from hover/pin)
- `render_overlay.h/.cpp` and `Renderer::set_overlay` / `draw_overlays`:
  - Hovered node's splitting plane as a translucent yellow quad clipped to the level
  - Picked face: lifted fill plus a screen-space outline about 3 pixels wide
  - `region_outline_mesh` when a hovered node owns several faces on its plane (interior seams stay closed)
  - Green standing AABB around the camera (5 ft 9 in tall, 0.25 m XY, 1.64 m below the eyes, 0.11 m above) so Aux can see the collision volume through walls
  - SSAO treats that standing AABB as an occluder: the box is Aux-only, it does not write depth, and FPV sits inside it
- A thicker test world: two yawed (non-axis-aligned) solid pillars in room B, so the compiler has to cut polygons for real
- Viewer:
  - Painter's-order draw (depth test switchable off); SSAO still fills nearest depth when that path is active
  - **Node BSP** pane (View menu): tree stats, balance weight, painter's order, depth test
  - Slide the camera along walls
  - Line of sight to a draggable target
  - Native `tut04_bsp_node_compiler.imgui.ini` / `tut04_bsp_node_compiler.ini` next to the exe
- `view_aux`:
  - **Aux view** pane (View menu)
  - Same mesh and overlays with its own Google Earth orbit camera (no FPV)
  - **Back-face culling** checkbox (default on): dollhouse of inward-facing walls; independent of Render
  - Always depth-tests (the mesh is sorted for the player eye, not this camera)
  - Same SSAO as the main view, composited onto the Aux display texture before bloom
  - **Camera frustum** checkbox draws the main camera clip volume in Aux only
  - **Annotation colors** has **Frustum fill**, **Frustum wireframe**, fill RGB, and **Frustum alpha**
- **Annotation colors** pane (View menu):
  - ColorEdit pickers for plane, face, face edges, solid cell, camera AABB, and camera frustum
  - **Frustum fill**, **Frustum wireframe**, and **Frustum alpha**
  - **Highlight glow** blooms the hovered face outline; **Glow intensity** and **Glow radius** set the bloom
  - **Reset** restores those too
  - Native builds persist the RGB values and those frustum options in `tut04_bsp_node_compiler.ini`
- Tests:
  - Tree invariants
  - Point classification against a brute-force oracle
  - Segment queries
  - Draw order against ray casts
  - Pick ray and picked faces (`BspPick.*`)
  - Overlay geometry (`RenderOverlay.*`)

## Concepts

- **The recursion:**
  - `build(polygons)`: choose a splitter, make a node, classify and split the rest into front and back lists, recurse on each
  - A front list that comes out empty is open space
  - A back list that comes out empty is solid
  - The last polygon in a list yields a node whose back is solid and front is empty
- **Choosing a splitter:**
  - A bad splitter cuts many polygons, and every cut makes more polygons that may need cutting again
  - Finding the perfect tree is infeasible, so settle for a greedy rule: try each candidate plane, count how many polygons it splits, take the lowest
  - Faces on a plane already scored can be skipped, because they score the same and a tie goes to the first
  - One level of lookahead only
  - Scoring only classifies; nothing is cut until a candidate wins
- **Balance:**
  - Equal front and back counts keep the tree shallow, so lookups cost about the same everywhere
  - Frame-time consistency can matter more than best-case speed
  - This project scores a candidate as `splits + balance_weight * |front - back|` (a cut polygon counts on both sides), lowest wins
  - Weight 0 chases the fewest cuts; a big weight chases balance
- **Same-facing and opposite-facing polygons on the splitter's plane:**
  - Two coplanar polygons with the same normal belong in the same node
  - Two coplanar polygons with opposite normals must not share a node: the opposite one goes to the *back* list and becomes its own node with the flipped plane
  - Lesson 03 sent every on-plane polygon to the front; this is the refinement it promised
  - The test world itself uses thick walls and closed solids (empty front, solid back), not zero-thickness pairs
- **Back-to-front draw:**
  - At each node, if the camera is in front of the plane, draw the back subtree, then the node's polygons, then the front subtree; otherwise the mirror image
  - Painter's order is correct without a z-buffer, which matters for translucent surfaces
  - A test that fires random rays and checks the farther hit is always drawn first proves it
- **Line of sight / collision:**
  - Walk a segment down the tree; where it crosses a node's plane, split it there and test both halves
  - Reaching solid space means blocked
  - With thick walls and closed pillars, solid space alone blocks sight through walls
  - The implementation may still treat a crossing through a face polygon as blocked (harmless extra)
  - Quake authored the same idea as **brushes** (convex solid volumes); lessons 11-12 return to brushes as the editor input
- **Collision:**
  - The viewer moves the camera one axis at a time, in steps of at most 10 cm
  - Drops a step when the standing box (5 ft 9 in tall, 0.25 m in XY, 0.11 m up, 1.64 m down) would overlap solid space or a wall
  - Earth can leave that box overlapping solid; entering FPV lifts or shifts the eyes to a nearby free pose before the slide runs
  - You slide along walls instead of sticking and stop at a stair riser the eyes can see over
  - Touching a wall does not count as an overlap
  - It is a box test, not a physics engine
- **Flat arrays:**
  - Indices instead of pointers make serialization (lesson 10) trivial and keep traversal cache friendly
  - A child is a node index or one of two sentinels (`c_child_solid`, `c_child_empty`) instead of a null to dereference
  - Nodes are stored in pre-order and own a contiguous range of polygons
- **Reading the tree window:**
  - Front children hang to the left and back children to the right, so a node is always drawn over the midpoint of its two children (`bsp_layout_2d`: every terminator takes the next slot left to right, nothing overlaps)
  - The default view is **Rotate CCW** with **Compact** 0.75: the root sits on the left, front children hang down, and back children hang up
  - Uncheck **Rotate CCW** in **BSP tree options** to put front children back on the left
  - **Compact** packs slot and row spacing so the edges get shorter; node and label size still follow **Zoom**
  - **BSP tree options** (View menu) holds Zoom, Compact, Rotate CCW, Unpin, and Solid S annotate
  - The orange line is the walk `classify_point_solid` makes for the camera: at each node it takes the front link or the back link (`bsp_find_path`), and it ends in an empty or solid square
  - A **green** node is one whose polygons face the camera (the eye is strictly on the plane's front side) and are not entirely outside the view frustum (`bsp_nodes_in_view`)
  - That is *plausibly visible*, not *visible*: a wall behind another wall still counts, which is exactly the gap the PVS closes in later lessons
  - Hover a node to tint its polygons yellow and the polygons of its whole subtree faint cyan in the 3D view
  - Click to pin the node so the tint stays after the mouse goes back to the scene
  - The tint works on the tree's own (split) polygons, so it needs "Draw in BSP back-to-front order" on
- **Picking a face:**
  - The mouse position becomes a ray: unproject the point at depth 0 (the near plane) and at depth 1 with the inverse of the view-projection (`bsp_screen_ray`, WebGPU depth runs 0 to 1)
  - The nearest polygon the ray crosses wins, but only from the front: the ray must run against the polygon's normal, because a face seen from behind is culled and solid space is never visible
  - The hit must also lie inside the polygon (`polygon_contains_point`)
  - The node that owns the polygon is found from the per-node polygon ranges
  - Picking runs only when the mouse is free and ImGui does not want it, so it never competes with hovering a tree node
- **Drawing a highlight over the scene:**
  - A highlight must not change the scene's own mesh, and it should let the scene show through
  - The renderer keeps overlay meshes in separate slots and draws them after the scene: the plane and the picked face with alpha blending (no depth writes), the outline as a screen-space wire
  - The picked face is moved 1 cm along its normal so it does not fight the wall for depth
  - The node plane is lifted 1 cm both ways for the same reason (it is double-sided and often coplanar with a wall)
  - The outline is a screen-space wire: each edge is a quad the shader expands to about 3 pixels, with a soft fringe, so the stroke stays the same width in the main view and the Aux view
  - A hovered node that owns more than one face on its plane uses `region_outline_mesh` so shared interior edges are skipped
  - The Face slot also always holds a green standing AABB around the camera (`aabb_overlay_mesh`, 5 ft 9 in tall, half-extents 0.25 m in XY and 0.88 m in Z, eyes near the top) with depth testing off, so an Aux orbit can see the collision volume through walls
- **Why the pillars:**
  - An axis-aligned set of rooms alone can compile with 0 splits if the splitter chases fewest cuts
  - Yawed solid pillars in room B make cuts the usual case (their angled faces span room floors and walls)
  - Weight 0 may still dodge splits with a lucky order; weight 0.5 and up should show cuts
  - That is the case the splitter score exists for.

## Steps

1. Copy `tuts/03_bsp_node_theory/` to `tuts/04_bsp_node_compiler/` and add the `pvs_add_tutorial(...)` line to `CMakeLists.txt` (copy lesson 03's, with the new names). Drop any `tests/*.cpp` that is unchanged from an earlier lesson.
2. Define `Bsp_node` (plane index, front, back, polygon range, depth), `Bsp_tree` (nodes, planes, polygons, root, stats), and the two sentinels (`bsp_compile_node.h`).
3. Implement the greedy splitter chooser (`choose_splitter_`) with the score `splits + weight * |front - back|`. Score only the first polygon of each distinct plane: later faces on that plane score the same, and a tie goes to the first.
4. Implement `build` recursively: reserve the node slot first so it precedes its children, partition against the splitter's plane (`partition_polygons` from lesson 03), keep the same-facing on-plane polygons in the node, send the opposite-facing ones to the back list, and recurse. An empty front list ends in `c_child_empty`, an empty back list in `c_child_solid`. Assert the recursion depth in debug builds.
5. Write `validate_bsp`: indices in range, every node reachable exactly once, every polygon owned once, on its node's plane and facing its way, stats consistent.
6. Implement `classify_point_solid`: walk down, front when on the plane, stop at a sentinel. Test it against a brute-force oracle (the world's union is the box 12 x 6 x 3, so a point is empty exactly when it is inside).
7. Implement `line_of_sight_clear`: both ends in front (or touching) go front, both behind go back, otherwise cut at the crossing, test the node's polygons there, then test both halves. Test it against an oracle that knows where the doorway and the X walls are.
8. Use `polygon_contains_point` from the lesson 03 plane (`#include <geom/plane.h> // lesson 03`) for the polygon rule above. This lesson does not keep its own plane.
9. Implement `bsp_back_to_front` and test it with random rays from random eye positions (the farther of two hits must come earlier).
10. In the renderer, add `Draw_options::depth_test` (two extra pipelines with depth compare `Always` and no depth writes) so you can see painter's order do the work alone. When SSAO is on, call `write_ssao_depth` before that painter's-order pass and load the filled depth so contacts still occlude.
11. Add the two crossing walls to the test world (`<world/test.h>` in quake-tech-lib, pillars from lesson 02 snapshot; now 20 polygons) and update the world tests.
12. In `tut04.cpp`, compile the world, rebuild when the balance slider moves, re-upload the mesh in painter's order only when the order changes, and show tree stats, the camera's solid/empty state, and line of sight to a target you can drag.
13. Add `bsp_find_path`, `bsp_polygon_owners`, `bsp_subtree_nodes`, and `bsp_nodes_in_view` to `bsp_query` (small, pure, tested), and `compute_bsp_layout` in `bsp_layout_2d` (leaf slots left to right, parents over the midpoint of their children). Then write `ui_bsp_tree`: an ImGui window that draws edges, terminators, and nodes with the window draw list, hit-tests the mouse against the node circles on an `InvisibleButton` canvas (also accept parent-hierarchy hover clipped to the child rect: over a transparent child ImGui often leaves `HoveredWindow` on the parent), and returns the node to highlight. In `tut04.cpp` tint that node's polygons (and its subtree's) in the uploaded mesh, and also draw its faces as Face/Outline overlays so the highlight reads in the leaf view; re-upload only when the hovered or pinned node changes.
14. Add `bsp_pick` (test first: the center ray equals the camera forward, every face is picked from just in front of it, a face seen from behind is skipped). Add `render_overlay` (test first: the plane quad lies on its plane inside the level's box and faces its normal; the outline stays on its polygon, encodes each edge as a screen quad, and survives a repeated vertex), then the renderer's overlay slots and the translucent overlay and screen-space wire pipelines. In `tut04.cpp`, when the mouse is free and ImGui does not want it, turn the cursor into a ray, hand the picked node to the tree window (`picked_node`), and rebuild the face fill and outline overlays only when the picked face or the outline width changes. Rebuild the plane overlay only when the highlighted node changes.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut04_bsp_node_compiler tut04_bsp_node_compiler_tests
.\build\Release\tut04_bsp_node_compiler.exe
ctest --test-dir build -C Release -R tut04 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] `tut04_bsp_node_compiler_tests` passes: `BspCompileNode.*` (score, invariants, split counts, area conservation, random polygon soup), `BspQuery.*` (point oracle, line of sight oracle, draw order), `BspPick.*`, and `RenderOverlay.*`
- [ ] The panel reports the test world's tree. Trend with balance weight: more weight -> shallower or equal depth and at least as many splits. Angled pillars should produce splits at the default weight 0.5
- [ ] "Camera is in empty space" at the start; the line-of-sight target (9, 3, 1.5) reads **clear** through the doorway, and dragging its Y down to about 1 reads **blocked**
- [ ] With "Draw in BSP back-to-front order" on and "Depth test" off, the world still looks right from every angle and from both rooms
- [ ] With the BSP order off and the depth test off, the image breaks (walls draw over nearer walls). That is why the order matters
- [ ] **Collide with walls** on (in FPV): you cannot fly through the walls, floor, ceiling, or the X walls, you can fly through the doorway, and you slide along a wall instead of sticking to it. Zoom close to the floor or a wall in Earth, switch to FPV, and WASD still moves after the body is lifted or shifted clear
- [ ] The **BSP tree** window (View menu) starts rotated: the root is on the left, front children hang down, and back children hang up. **BSP tree options** (View menu) has Zoom, Compact (default 0.75), Rotate CCW, Unpin, and Solid S annotate. Uncheck **Rotate CCW** to draw front children on the left. At the start the orange camera path ends in an empty square, and the node for the shared wall facing room A is green while the node for the same wall's other side is not. Press Esc to free the mouse, hover a node: its polygons turn yellow in the 3D view (its subtree's faint cyan). Click a node to pin it, fly around, and the tint stays. Turning the BSP order off disables the tint, but the node's yellow plane quad still shows
- [ ] With the mouse free (Esc) and the cursor over a wall or the floor in the 3D view, that face gets a pink fill and a white outline about 3 pixels wide, a magenta ring marks its node in the tree window, and the line above the tree names the node. Moving the cursor over a window, or capturing the mouse, clears the face and the ring. Hovering a tree node still shows its tooltip, tint, and plane quad at the same time
- [ ] A green standing AABB around the camera matches the collision volume (wider than a cube in Z, eyes near the top). In **Aux view**, orbit outside a wall and the box still shows through the world; it follows the main camera as you fly. With **SSAO** on, Aux contacts darken the same way as the main view. Zooming far out still shows the rooms (near/far follow the world AABB). **Back-face culling** (default on) hides wall backs so the orbit is a dollhouse; uncheck to see both sides. Independent of **Render**. With **Camera frustum** on, a green translucent pyramid plus wireframe shows the main camera's near/far clip volume from outside; **Annotation colors** **Frustum fill** / **Frustum wireframe** / **Frustum alpha** change that look; unchecking **Camera frustum** hides it. It does not draw in the main view (the eye sits inside it)
- [ ] **Annotation colors** (View menu) changes those overlay colors in the 3D view; **Reset** restores yellow plane / pink face / white edges / green AABB and frustum, plus frustum fill, wireframe, and alpha. **Highlight glow** adds a bloom around the hovered face outline; **Glow intensity** and **Glow radius** change that bloom
- [ ] `BspQueryView.*` (path agrees with `classify_point_solid`, owners, subtree flags, nodes in view) and `BspLayout.*` pass
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut04_bsp_node_compiler.html` shows the same tree stats for the same input
- [ ] The compiled test world renders in painter's order with the depth test off
- [ ] The picked face fill and outline show in the browser too (move the mouse over a wall after pressing Esc)

**Understanding** (answer without looking)

- [ ] Why does the compile report 0 splits for the two rooms but at least 2 once the X walls are added?
- [ ] Why does the opposite-facing coplanar polygon go to the back list, and what would break if it stayed in the same node?
- [ ] Why does line of sight need the "inside a node polygon" rule in this world?
- [ ] What happens to the tree depth and the split count as the balance weight goes from 0 to 4? (Answer: depth falls or stays flat while splits rise or stay flat; past some weight nothing changes because balance already dominates.)

## Common mistakes

- Scoring only by splits (deep, lopsided trees) or only by balance (many needless splits)
- Not removing the used splitter from the lists (never terminates)
- Mixing the front and back child order between build and draw
- Putting opposite-facing coplanar polygons in the same node (the wall then looks right from one side only, and the solid/empty labels flip)
- Treating a point on a node plane as behind it (a camera standing on a wall plane would read as solid)
- Recursion depth overflow on large inputs (WASM stacks are small)

## Stretch

Make the balance weight a slider (the viewer already has one) and watch node count, depth, and split count respond. Then tint each polygon by the depth of the node that owns it. Or make the tree window draw each node as a size proportional to its subtree's polygon count.

## Agent shortcut

[agents/reproduce/04-bsp-node-compiler.md](../../agents/reproduce/04-bsp-node-compiler.md)

## Next

[05-bsp-leaf-compiler.md](05-bsp-leaf-compiler.md)
