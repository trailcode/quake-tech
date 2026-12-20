# `view_aux` (`tutorials/NN_name/view_aux.*`)

Dockable ImGui pane that shows an offscreen color target of the same scene the main view is drawing. Lessons 04-12. Earth-style orbit only (LMB orbit, RMB pan, wheel / W / S zoom); no FPV.

## Role

The main camera can sit in a leaf or FPV corridor while the aux camera orbits outside so you can see which leaves, portals, and overlays that draw set includes. Fill ranges and overlays come from the main eye (or a locked PVS set). The view-projection uses the aux camera; the headlamp stays at the main camera (plus a higher ambient floor) so an outside orbit is not a dark distant lamp. The image is an `InvisibleButton` so LMB/RMB orbit/pan do not drag the ImGui window.

## API

| Member                                    | Purpose                                                                                                                            |
| ----------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `init` / `shutdown`                       | Device and color format; release textures                                                                                          |
| `reset_camera(world_min/max)`             | Place the camera outside the AABB looking at its center                                                                            |
| `draw_gui(title, enable_nav, pick_pivot)` | ImGui window, resize, image; Earth LMB/RMB/wheel only over the image and `enable_nav` (not FPV). Hover does not steal W/S.         |
| `begin_pass` / `end_pass`                 | Clear color+depth render pass into the offscreen target                                                                            |
| `view_proj` / `screen_ray`                | Aux camera matrices and a ray for a pixel inside the image                                                                         |
| `open` / `hovered` / `camera`             | Window toggle, hover (for routing W/S away from the main Earth camera)                                                             |
| `follow(player)`                          | Per frame: with **Follow player** on, moves the aux camera and pivot by the player's motion since the last call                    |
| `follow_player`                           | Aux-pane **Follow player** checkbox (default on): the player stays in the same place in the pane; orbit, pan, zoom still work      |
| `show_frustum`                            | Aux-pane **Camera frustum** checkbox; clip volume is drawn in this pass                                                            |
| `show_active_portals`                     | Aux-pane **Active portals** checkbox; openings of the drawn leaf set                                                               |
| `portal_edge_px`                          | Aux-pane **Edge px** slider; white portal edge width (default 2.5)                                                                 |
| `show_hidden_leaves`                      | Aux-pane **Hidden leaves** checkbox (default off); leaves the main camera is not drawing                                           |
| `hidden_leaf_color`                       | Shared RGB for those leaves (default 0.25, 0.45, 0.95)                                                                             |
| `hidden_leaf_alpha`                       | Overlay alpha for those leaves (default 0.35)                                                                                      |

The color texture is `RenderAttachment | TextureBinding` so ImGui can sample it after the aux pass in the same submit. Lesson 11 draws that volume as a blue additive fill plus opaque edge bands (depth-tested against walls), and optional **Active portals** for openings of the leaves the main camera is drawing (transparent fill, opaque edges on `Frustum_edges`, **Edge px** slider, default 2.5). With **Portal frustum cull** off, those openings are blue with white edges. With the checkbox on, openings that meet the main-camera view cone stay blue/white; active openings that miss the cone use orange fill and amber edges. From lesson 07, **Hidden leaves** draws the culled leaf set in this pane only, one shared color (default transparent blue) with a color picker and **Alpha** slider. Overlay RGB values other than that hidden-leaf color are in the **Annotation colors** pane (View menu). Depth is a private `Depth32Float` matching the image size. Call `Renderer::draw` / `draw_overlays` with `Uniform_bank::Aux` in that pass ([renderer.md](renderer.md)).
