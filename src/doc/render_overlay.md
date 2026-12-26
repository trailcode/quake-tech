# `render_overlay` (`tuts/04_bsp_node_compiler/render_overlay.*`)

CPU-only geometry for the highlights the viewer draws over the scene: a node's splitting plane, the face under the mouse (a fill plus an outline), the standing player collision AABB, and the main camera frustum. Lesson: [04-bsp-node-compiler.md](../../docs/tutorials/04-bsp-node-compiler.md); lessons 05-13 carry a copy (07 also lifts portal overlays; lesson 12 does not draw them). No WebGPU here, so the tests (`tests/render_overlay_test.cpp`, suite `RenderOverlay`) run natively. The GPU side is `Renderer::set_overlay` / `draw_overlays` in [renderer.md](renderer.md).

## API

| Member                                           | Purpose                                                                        |
| ------------------------------------------------ | ------------------------------------------------------------------------------ |
| `polygon_bounds(polygons)`                       | Axis-aligned box around every polygon vertex                                   |
| `plane_overlay_mesh(plane, box, color, lift)`    | Plane clipped to `box`; empty if it misses. See lift note below                |
| `overlay_lifted_polygons(poly, n, lift)`         | Zero lift: one copy. Else two copies at `+/- lift` along `n`                   |
| `face_overlay_mesh(polygon, lift_m, color)`      | The polygon moved `lift_m` along its normal, as a fan of triangles             |
| `face_outline_mesh(polygon, width_m, lift_m, c)` | A band of triangles just inside every edge, moved `lift_m` along the normal    |
| `portal_wire_mesh(polygon, lift_m, color)`       | Portal edges as screen-quads; the wire shader expands them to the stroke width |
| `region_outline_mesh(polys, w, lift, c)`         | Outer boundary of coplanar faces; skips shared interior edges                  |
| `outline_width_m(distance_m)`                    | An outline width that looks about the same on screen at any distance           |
| `hairline_width_m(distance_m, pixels=1)`         | About `pixels` on screen at `distance_m` (default one pixel per face)          |
| `aabb_overlay_mesh(box, color)`                  | Six faces of an AABB; empty if any half-extent is not positive                 |
| `aabb_outline_mesh(box, color, width)`           | Edge bands of that AABB; empty if extents or width are not positive            |
| `frustum_overlay_mesh(view_proj, color)`         | Clip volume fill (six faces); empty if `view_proj` is singular                 |
| `frustum_outline_mesh(vp, color, viewer)`        | Hairline edges of that volume; empty if `view_proj` is singular                |
| `active_portal_overlay_mesh(...)`                | Drawn-leaf portal fills; optional view-cone color split; empty if none match   |
| `active_portal_outline_mesh(...)`                | Opaque hairline edges of those portals; same optional split                    |
| `hidden_leaf_outline_mesh(...)`                  | Opaque hairline edges of hidden-leaf polygons; `edge_pixels` from the Aux eye  |

All meshes are triangles only (no edge list) and use the polygon's winding: counterclockwise seen from the front. Non-zero plane/portal `lift` clears coplanar walls from either side; face overlays lift one way only.

## Plane overlay

`plane_overlay_mesh` builds a square on the plane, centered on the box's center projected onto the plane, with half-size equal to the box diagonal (projection never moves a point farther from that center, so the square covers the box). It then clips the square to the six box faces with `split_polygon`, keeping the front piece of each face's half-space. Clipping a convex polygon by half-spaces stays convex, so the result is a fan of triangles like any other polygon. A non-zero `lift_m` (the viewer uses 1 cm) then emits two copies through `overlay_lifted_polygons`, one on each side of the plane: node planes and initial portals are double-sided and often share a surface with a wall, so a single-sided lift would still flicker from the other side.

## Face overlay and outline

- **Lift.** Face fill and outline sit `lift_m` (the viewer uses 1 cm) in front of the wall (one side: faces are one-sided). Coplanar triangles drawn with a depth test of `Less` would flicker, so the highlight is moved off the surface instead of relying on a depth bias, which varies between backends.
- **Why a band, not lines.** The GPU's line primitive is one pixel wide, which does not stand out. The outline is a quad of two triangles per edge, from the polygon's own corners to inset corners.
- **Miter.** Each inset corner is where the two neighbouring edges' offset lines meet: `width * (n_before + n_after) / (1 + dot(n_before, n_after))`, with `n` the in-plane unit direction from an edge into the polygon. A right angle gives a point `width * sqrt(2)` from the corner, so the band has an even width. The divisor has a floor so a very sharp corner cannot shoot far away.
- **Cap.** The width is at most a quarter of the polygon's inradius estimate (twice the area over the perimeter), so a small face keeps some fill and the band never crosses over itself.
- **Repeated vertices.** A vertex that repeats its predecessor has no edge direction, so it is dropped first (split pieces can produce them).
- **Width by distance.** `outline_width_m` is `distance * 0.006` within 2 cm and 30 cm, about 3 pixels at the viewer's field of view. The viewer rebuilds the outline when the picked face changes or the width crosses a 2 mm step.
- **Region outline.** `region_outline_mesh` outlines the outer boundary of several coplanar polygons and skips edges shared by two faces. Hovering a node that owns more than one face on its splitting plane uses this so per-face insets do not leave gaps along interior seams. The picked face still uses `face_outline_mesh`.

## Player AABB

`aabb_overlay_mesh` builds six quads around `center` with the given half-extents (winding out of the box). The viewer appends it to the Face overlay as a green standing player box: 5 ft 9 in tall, XY half-extent `c_camera_radius_m` (0.25 m), 1.64 m below the eye and 0.11 m above, rebuilt whenever the camera moves. Face uses `depth_test = false` so the Aux view can see the box through walls. Lesson 11 draws `aabb_outline_mesh` (full-green hairlines ~2 px from the Aux eye) in `Frustum_edges` with the frustum, Aux only: from inside the box those edges would fill the main view.

## Camera frustum

Unproject the eight WebGPU clip corners (`x/y` in `-1..1`, depth `0` near and `1` far) through `inverse(view_proj)`. `frustum_overlay_mesh` emits the six quads; `frustum_outline_mesh` emits `face_outline_mesh` bands whose width is `hairline_width_m` from each face to `viewer_pos` (the Aux camera), about two pixels. `draw_overlays` draws both slots only with `Uniform_bank::Aux` (from inside the volume the near plane would fill the main view). Aux **Camera frustum** is the on/off. **Annotation colors** holds fill RGB, **Frustum fill**, **Frustum wireframe**, and **Frustum alpha** (`aux_show_frustum`, `aux_show_frustum_wireframe`, `aux_show_frustum_fill`, `aux_frustum_alpha` in `viewer.ini`). Lessons 04-10 draw green fill (default alpha 0.12, depth off) and green opaque edges. Lesson 11 uses blue additive fill (`Frustum`, default alpha 0.18, depth tested so the volume cuts against walls) plus full-green opaque edges (`Frustum_edges`).

## Active portals

`active_portal_overlay_mesh` copies each portal whose `leaf_a` or `leaf_b` is marked in `drawn_leaf`, lifted like other portal overlays. `active_portal_outline_mesh` emits `face_outline_mesh` hairlines (`hairline_width_m` from the Aux eye, `edge_pixels` wide) for the same set. Lesson 11 marks the leaves the main camera is drawing (PVS, leaf AABB frustum, and portal frustum cull when that checkbox is on), puts the fill in `Overlay_slot::Active_portals` (transparent blue, alpha 0.40, Aux only), and puts the edges on `Frustum_edges` (opaque white, default 2.5 px) so they are not darkened by the fill. When **Portal frustum cull** is on, both meshes take the main-camera view cone: a portal that meets `polygon_in_frustum` (sides and far; near skipped) keeps the in-cone fill and edges; an active portal that misses the cone uses the miss fill (default orange) and miss edges (default amber). With the checkbox off, every active portal uses the in-cone colors. Default on; `aux_show_active_portals` and `aux_portal_edge_px` persist in `viewer.ini`. Overlay RGB values (including **Active portal edges**, **Active portals (miss view)**, and **Active portal miss edges**) are edited in the **Annotation colors** pane and persist as `color_*` keys (`color_active_miss`, `color_active_miss_edge`).

## Used by

`src/main.cpp` / `tutNN.cpp`: the hovered or pinned node's plane (yellow, rebuilt only when the node changes, lifted 1 cm both ways), the picked face from [bsp_pick.md](bsp_pick.md) (pink fill, white outline), the standing player AABB (green fill in both views; lesson 11 adds full-green hairline edges in Aux only), and the main camera frustum (Aux only). BSP-tree hover plane/faces/outline and the Face slot (it always includes the AABB) use `set_overlay(..., depth_test = false)` so they draw through walls. Lesson 07 draws initial portal edge frames on `Overlay_slot::Portal_edges` (`portal_wire_mesh`, screen-space stroke with a soft fringe; default blue, 2 px) and optional fills through `overlay_lifted_polygons` into `Overlay_slot::Portals`. All of these go to the renderer's overlay slots.

## Direction

Portal clipping (lesson 08) still works on the unlifted portal polygons; lift is draw-only.
