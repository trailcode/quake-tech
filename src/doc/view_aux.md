# `view/view_aux` (`quake-tech-lib/include/view/view_aux.h`, `quake-tech-lib/src/view_aux.cpp`; lessons 04-13 keep `view_aux.*`)

Dockable ImGui pane that shows an offscreen color target of the same scene the main view is drawing. Lessons 04-13 keep a local copy because the pane last changed in lesson 13. The application includes `<view/view_aux.h>`. Earth-style orbit only (LMB orbit, RMB pan, wheel / W / S zoom); no FPV.

## Role

The main camera can sit in a leaf or FPV corridor while the aux camera orbits outside so you can see which leaves, portals, and overlays that draw set includes. Fill ranges and overlays come from the main eye (or a locked PVS set). The view-projection uses the aux camera; the headlamp stays at the main camera (plus a higher ambient floor) so an outside orbit is not a dark distant lamp. **Back-face culling** in this pane (default on) is independent of **Render**: walls face into empty, so cull is what makes an outside orbit a dollhouse. The pass always depth-tests because the mesh is sorted for the player eye rather than this camera. The image is an `InvisibleButton` so LMB/RMB orbit/pan do not drag the ImGui window.

## API

| Member                                    | Purpose                                                                                                                       |
| ----------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| `init` / `shutdown`                       | Device and color format; release textures                                                                                     |
| `reset_camera(world)`                     | Place the camera outside the AABB looking at its center                                                                       |
| `draw_gui(title, enable_nav, pick_pivot)` | ImGui window, resize, image; Earth LMB/RMB/wheel only over the image and `enable_nav` (not FPV). Hover does not steal W/S.    |
| `begin_pass` / `end_pass`                 | Clear color+depth render pass into the offscreen scene target                                                                 |
| `color_view` / `depth_view`               | Scene color and sampleable depth from that pass; SSAO reads both                                                              |
| `display_view`                            | Texture ImGui samples after SSAO and bloom                                                                                    |
| `view_proj` / `screen_ray`                | Aux camera matrices (near/far fit the world AABB so zooming out does not clip rooms) and a ray for a pixel inside the image   |
| `open` / `hovered` / `camera`             | Window toggle, hover (for routing W/S away from the main Earth camera)                                                        |
| `follow(player)`                          | Per frame: with **Follow player** on, moves the aux camera and pivot by the player's motion since the last call               |
| `follow_player`                           | Aux-pane **Follow player** checkbox (default on): the player stays in the same place in the pane; orbit, pan, zoom still work |
| `back_face_cull`                          | Aux-pane **Back-face culling** checkbox (default on): dollhouse of inward-facing walls; independent of Render                 |
| `show_frustum`                            | Aux-pane **Camera frustum** checkbox; clip volume is drawn in this pass                                                       |
| `show_frustum_wireframe`                  | **Annotation colors** **Frustum wireframe** (default on); screen-space edges of that volume                                   |
| `show_frustum_fill`                       | **Annotation colors** **Frustum fill** (default on); translucent clip-volume faces                                            |
| `frustum_alpha`                           | **Annotation colors** **Frustum alpha** slider (0.02-1.00; default 0.12 in 04-10, 0.18 from lesson 11)                        |
| `show_active_portals`                     | Aux-pane **Active portals** checkbox; openings of the drawn leaf set                                                          |
| `portal_edge_px`                          | Aux-pane **Edge px** slider; white portal edge width (default 2.5)                                                            |
| `show_hidden_leaves`                      | Aux-pane **Hidden leaves** checkbox (default off); leaves the main camera is not drawing                                      |
| `hidden_leaf_color`                       | Shared RGB for those leaves (default 0.25, 0.45, 0.95)                                                                        |
| `hidden_leaf_alpha`                       | Overlay alpha for those leaves (default 0.35)                                                                                 |
| `show_hidden_leaf_outlines`               | Aux-pane **Hidden leaf outlines** checkbox (default off); shown only when Hidden leaves is on                                 |
| `hidden_leaf_outline_color`               | Outline RGB (default 0.70, 0.88, 1.00)                                                                                        |
| `hidden_leaf_outline_px`                  | Outline width in pixels (default 2, range 0.5-8)                                                                              |

The scene color and display textures are `RenderAttachment | TextureBinding`. Depth is `RenderAttachment | TextureBinding` so SSAO can sample it. After the Aux pass, `Renderer::resolve_aux_scene` writes SSAO (or a color copy when SSAO is off) onto the display texture, then bloom adds highlight glow there. ImGui samples `display_view()`. The Aux camera position orients the reconstructed normals. The same **SSAO** checkbox and sliders as the main view apply, including the standing player AABB from lesson 04. **Camera frustum** in this pane is on/off. **Annotation colors** has **Frustum fill** (default on), **Frustum wireframe** (default on), fill RGB, **Frustum alpha**, and from lesson 11 **Camera lines** for the edges. Lesson 11 fill is a blue additive volume (depth-tested against walls); earlier lessons use a green translucent fill. Optional **Active portals** show openings of the leaves the main camera is drawing (transparent fill, screen-space edges on `Active_portal_edges`, **Edge px** slider, default 2.5). With **Portal frustum cull** off, those openings are blue with white edges. With the checkbox on, openings that meet the main-camera view cone stay blue/white; active openings that miss the cone use orange fill and amber edges. From lesson 07, **Hidden leaves** draws the culled leaf set in this pane only, one shared color (default transparent blue) with a color picker and **Alpha** slider. **Hidden leaf outlines** (default off) adds screen-space edges (default 2 px) with a separate color. `view_proj` fits near and far to the world AABB from `reset_camera`. Overlay RGB values other than that hidden-leaf color are in the **Annotation colors** pane (View menu). Depth is a private `Depth32Float` matching the image size. Call `Renderer::draw` / `draw_overlays` with `Uniform_bank::Aux` in that pass ([renderer.md](renderer.md)).
