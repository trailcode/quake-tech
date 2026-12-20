# `renderer` (`tutorials/NN_name/renderer.*`)

Depth-tested WebGPU mesh renderer used by tutorials 02 and later (tutorial 01 keeps the original single-triangle scaffold renderer). Tutorials 02 and 03 share an identical copy of these files. Tutorial 04 adds `Draw_options::depth_test` (two extra fill pipelines with depth compare `Always` and no depth writes) so painter's order can be shown without the z-buffer; the edge pipeline always depth-tests. Tutorial 04 also adds the overlay slots (`set_overlay` / `draw_overlays`, below) for the node-plane and picked-face highlights. Tutorial 06 adds the optional per-leaf `fill_ranges` to `draw`; lessons 04 and 05 do not have that parameter.

## API

| Member                                                    | Purpose                                                                                                                            |
| --------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `init(device, format, error)`                             | Create the shader, uniform buffer, and three pipelines                                                                             |
| `shutdown()`                                              | Release everything created by `init` and `set_mesh`                                                                                |
| `resize_depth(w, h, error)`                               | (Re)create Depth32Float plus the offscreen scene color and SSAO targets; call after every surface resize                            |
| `depth_view()`                                            | Depth attachment view for the caller's render pass                                                                                 |
| `scene_color_view()`                                      | Offscreen scene color target; the main scene pass draws here, not onto the swapchain                                                |
| `resolve_scene(...)`                                      | Blit the offscreen scene onto `dest`; when `ssao.enabled` is true, darken contacts from depth first                                |
| `set_mesh(mesh)`                                          | Upload vertex, triangle-index, and edge-index buffers                                                                              |
| `set_clear_color` / `get_clear_color`                     | Clear color held for the caller's render pass                                                                                      |
| `draw(pass, view_proj, camera_pos, options, fill_ranges, bank)` | Write the uniforms for `Uniform_bank` (`Scene` or `Aux`) and draw the mesh into an already-begun pass; optional `fill_ranges` (lesson 06) draws one call per index range |
| `set_overlay(slot, mesh, depth_test, alpha)`                    | Upload a triangle mesh into an overlay slot (`Hidden_leaves`, `Portals`, `Active_portals`, `Plane`, `Face`, `Outline`, `Frustum`, `Frustum_edges`, or lesson 12 `Csg`); an empty mesh clears the slot; optional `depth_test` (default true); `alpha` 0 keeps the slot default |
| `draw_overlays(pass, view_proj, camera_pos, options, bank)`     | Draw every filled slot after `draw` in the same pass, in slot order, using the same `Uniform_bank` as that pass                    |

`Draw_options`: `back_face_cull`, `edges` (draw the edge list as lines), `depth_test` (tutorial 04 and later; default true), `lighting` + `light_radius_m` / `light_intensity` / `ambient`, `grid` + `grid_spacing_m`.

## Overlays

Eight slots in lesson 12, plus `Hidden_leaves` from lesson 07, each one mesh (triangles only, `Vertex` layout as the scene mesh): `Hidden_leaves` (lesson 07: translucent fill of leaves the main camera is not drawing; Aux only; drawn first), `Portals` (lesson 07: all initial portals), `Active_portals` (lesson 11: translucent blue fill of currently drawn leaves' openings; Aux only), `Plane` (the hovered node's splitting plane), `Face` (the picked face's fill plus the green standing player AABB), `Outline` (that face's edge band), `Frustum` (main camera clip volume fill; Aux only), `Frustum_edges` (lesson 11: opaque hairlines of that volume, the player AABB, and active-portal edges; Aux only), and `Csg` (lesson 12 slot, alpha 0.55). The lesson 12 viewer does not use `Csg`: the fixture is part of the scene mesh, on a flat floor. Earlier lessons omit the later slots. Lessons 04-06 omit `Portals` and `Hidden_leaves` (four slots including `Frustum`). Lessons 04-10 have no `Active_portals` or `Frustum_edges`. Meshes come from [render_overlay.md](render_overlay.md). Translucent slots use the blended pipeline: `fs_overlay` returns the vertex color with alpha from `uniforms.params.w` (Portals 0.45 in lesson 08 for clipped openings; Active_portals 0.40 in lesson 11; Plane/Face 0.35; Hidden_leaves default 0.35, overridden by the Aux **Alpha** slider; Frustum 0.12 in lessons 04-10, 0.18 in lesson 11), unlit, no depth writes. Lesson 11 draws `Frustum` with additive blend (`SrcAlpha` / `One`) so overlapping faces stack as a volume, depth-tested so walls cut it. `Outline` and `Frustum_edges` use `fs_outline`: opaque, unlit. `set_overlay(slot, mesh, depth_test = true, alpha = 0)` chooses depth `Less` (default: portals, hidden leaves; lesson 11 frustum fill and edges) or `Always` (BSP-tree hover plane/faces/outline, and Face because it always includes the player AABB so the Aux view can see it through walls). Slot order is draw order, so `Hidden_leaves` sits under the other highlights and the outline lands on top of the fill; lesson 12 `Csg` is last. The overlays draw in both the leaf and node views, and they do not touch the scene mesh, so a highlight never forces a mesh re-upload. `Hidden_leaves` draws only in the Aux pass.

`Portals` and `Active_portals` (lessons 07-11, 13 and `src/`) draw as a **screen door**: the `fs_overlay_door` pipeline keeps a pixel when the slot alpha beats a dither threshold and discards the rest. `Renderer::door_options()` (`Door_options`) sets the Portals and Active_portals opacity, the dither cell size in pixels, and the pattern (Bayer 4x4, checker, bars); the **Annotation colors** pane edits them. The values ride in `Uniforms.door`. Kept pixels are opaque, depth tested, and write depth, so there is no blending and no sorting. With `depth_test` false the slot falls back to the alpha-blended no-depth pipeline.

`fill_ranges` (lesson 06) is a `std::vector<Index_range>*`, which may be null. With ranges, filled triangles are drawn one `DrawIndexed` per range, in order (the leaf view draws one range per leaf). Null or empty draws the whole triangle list in one call, as before. Edges ignore the ranges.

## Shading

- One uniform buffer (`Uniforms_gpu`, 112 bytes: `mat4` plus three `vec4`) visible to the vertex and fragment stages.
- Headlamp: per-pixel point light at `camera_pos`. Lambert diffuse, squared falloff to zero at `light_radius_m`, plus an `ambient` floor. No shadows. Back faces (culling off) are lit with the normal flipped, using `front_facing`.
- Grid: darkens thin lines every `grid_spacing_m` from the world position; the two axes perpendicular to the dominant normal axis are the surface coordinates, anti-aliased with `fwidth`.
- Edge lines (`fs_edge`) are plain black and ignore lighting.

## Invariants

- `device` must outlive the `Renderer`.
- GLM matrices are column-major, the same layout WGSL `mat4x4f` expects. `Uniforms_gpu` is all `vec4` / `mat4` so C++ and WGSL layouts match; keep the `static_assert` on its size in step with the WGSL struct.
- The mesh is already in world space: the vertex shader passes `position` through as the world position.
- Pipelines use `Depth32Float`, `Less`, and depth writes. Overlay fills (Plane/Face, and lesson 11's additive Frustum) are blended and do not write depth; they depth-test by default, with matching `*_nodepth` pipelines when `set_overlay(..., depth_test = false)` (BSP-tree hover). The ImGui pass is separate and has no depth state.
- `draw_overlays` writes the same uniform buffer bank as `draw`, and queue writes apply before the pass runs. So call it with the same `view_proj`, `camera_pos`, light and grid options, and `Uniform_bank` as the `draw` in that pass. Otherwise the scene draw would read the overlay's values. The aux view needs its own bank (`Uniform_bank::Aux`) so one submit can hold both the offscreen and surface passes.
- `draw` is a no-op until a mesh is set.
- Only the render thread may call these.

## Direction

Tutorial 06 keeps this renderer and adds the optional per-leaf ranges; `render_world` ([render_world.md](render_world.md)) builds those ranges on the CPU. Per-leaf GPU buffers are not needed for that. The application renderer draws the scene to an offscreen color target, then `resolve_scene` composites it to the swapchain. **SSAO** reconstructs world positions from depth, samples a 16-tap hemisphere, blurs the occlusion, and multiplies it into the scene color. `Ssao_options` carries `enabled`, `radius_m` (default 0.55), `bias_m` (default 0.03), and `strength` (default 0.85). Tutorials still draw straight to the surface. Not built yet: a procedural starfield (fullscreen triangle at depth 1, hash-based stars; needs an opening in the test world to be visible).

## Sky

`Renderer::draw_sky(pass, view_proj, bank)` draws the procedural space sky ([render_sky.md](render_sky.md)) with its own pipeline, lazily created on first use. Call it right after beginning a pass, before `draw`; bank 0 is the main pass and 1 the aux pass (separate uniform buffers, same reason as `Uniform_bank`). `sky_options()` exposes the toggle and sliders. With the sky off the pass shows the clear color.
