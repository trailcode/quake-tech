# Architecture (`arch`)

Developer overview. Current behavior lives in the module pages next to this file; open design lives in [plans/](plans/). User-facing build and run steps are in the root [README.md](../../README.md).

## Status

The application lives in `src/` (`quake-tech` / `quake-tech_tests`). Tutorial snapshots sit under `tuts/NN_name/` (`tut01_scaffold` ... `tut13_csg_brushes`), each with its own `_tests` target. Lesson 03 adds plane classification and polygon splitting on top of the lesson 02 viewer (window, WebGPU, depth buffer, ImGui, fly camera, two-room test world). Lesson 04 adds the solid node BSP compiler and its queries ([bsp_compile_node.md](bsp_compile_node.md), [bsp_query.md](bsp_query.md)), mouse picking of a face ([bsp_pick.md](bsp_pick.md)), and the highlight overlays drawn over the scene ([render_overlay.md](render_overlay.md)). Lesson 05 adds the standing player box, FPV slide, and unstick ([view/view_collide.h](../../quake-tech-lib/include/view/view_collide.h), [bsp_query.md](bsp_query.md)). Lesson 06 adds the solid leaf-tree types ([bsp_leaf_tree.md](bsp_leaf_tree.md)), the PVS run-length codec ([pvs_encode_rle.md](pvs_encode_rle.md)), the solid leaf compiler ([bsp_compile_leaf.md](bsp_compile_leaf.md)), leaf-tree queries ([query_leaf.md](query_leaf.md)), and per-leaf draw data ([render_world.md](render_world.md)); the leaf view is the default viewer. Lesson 07 adds a placeholder PVS ([pvs_set.md](pvs_set.md)), PVS-driven leaf draw, and initial oversized portals ([portal_build.md](portal_build.md)). Lesson 08 clips those portals to openings between empty leaves, removes duplicates, and attaches each survivor to its two leaves. Lesson 12 records CSG boolean rules, coplanar policy, and box fixtures ([csg_bool.md](csg_bool.md), [plans/csg-clipper.md](plans/csg-clipper.md)); its viewer is a flat floor and that solid, not the lesson 11 hub. Lesson 13 adds brushes and the tree clipper ([csg_brush.md](csg_brush.md), [csg_clip.md](csg_clip.md), [csg_world.md](csg_world.md)) and walks the compiled CSG rooms world on the lesson 11 path. The application lives in `src/` as the `quake-tech` target: it generates a seeded random rooms world from brushes, compiles the leaf tree, portals, and PVS on **Generate CSG world**, and walks it with the lesson 11 path. The solid node tree from lesson 04 is optional debug in `src/` (lazy build: **Build node oracle**, BSP tree Node geom, or painter's-order draw); tutorial snapshots 04-11 and 13 still compile it eagerly. Tutorial folders stay frozen snapshots. The module map below is the shape the tutorial ladder ([docs/tutorials/](../../docs/tutorials/)) builds toward. *exists* means the module is in `src/` and in the newest tutorial folder. *lib* means the shared copy lives in `quake-tech-lib` under `namespace qt`; the lesson that introduces or last changes the module keeps a local copy with the same names, so later lessons call `qt::build_test_world()` while the introducing lesson still calls `build_test_world()`.

## Pipeline (planned)

Offline (compile) stage, CPU only, no GPU or window dependency:

```
brushes (CSG) or hand-listed polygons
  -> solid-leaf BSP compile      nodes hold a plane; leaves hold convex polygon batches; back of a node may be solid
  -> portal generation           one portal per node plane, clipped by the tree, pushed down to the leaves
  -> PVS calculation             per-leaf set of leaves that can possibly be seen (anti-penumbra flood)
  -> PVS compression + save      zero-run-length encoded bit sets in the compiled world file
```

Quake authors **brushes** (convex polyhedra / half-space intersections); the compiler emits only visible faces and collision. Tutorials feed polygon soup that already obeys the solid-leaf rule (empty in front of every face, solid behind): thick walls, doorway tunnels, closed pillars. Lessons 12-13 replace hand-authored faces with `csg_brush` operations.

Runtime (render) stage, every frame:

```
camera position -> find leaf (walk tree)
  -> leaves in that leaf's PVS
  -> frustum cull leaf AABBs
  -> optional portal-frustum cull (camera leaf kept; other leaves need a portal that meets the view cone)
  -> upload/draw leaf polygons (WebGPU, offscreen color + depth)
  -> SSAO composite to the swapchain and the Aux display texture
  -> ImGui
```

## Module map

Stems follow [file-naming.md](../../agents/conventions/file-naming.md) (`kind_detail`). Names are targets, not commitments; the lesson that introduces a module may refine them.

| Module (stem)            | Role                                                                | Lesson | Status |
| ------------------------ | ------------------------------------------------------------------- | ------ | ------ |
| `main`                   | App entry: GLFW, WebGPU init, ImGui, frame loop                     | 01     | exists |
| `renderer`               | WebGPU pipelines, mesh buffers, depth texture, draw into a pass     | 01-02  | exists |
| `render/camera`          | Fly and orbit camera: mouse look, WASD, speed, view and projection  | 02     | lib    |
| `geom/polygon`           | Convex polygon, normal, area, and used_as_splitter                  | 02     | lib    |
| `geom/mesh`              | Vertex, Mesh, Index_range, fan triangles, edge list, mesh build     | 02     | lib    |
| `world/test`             | Hardcoded two-room test world (replaced by generated input)         | 02     | lib    |
| `geom/plane`             | Plane, classify point / polygon, split, partition polygons          | 03     | lib    |
| `geom/aabb`              | Axis-aligned box (`lo` / `hi`), center, extent                      | 03     | lib    |
| `bsp/compile_node`       | Solid node-tree compiler, splitter choice, balance                  | 04     | lib    |
| `bsp/query_leaf`         | Leaf find, solid/LOS/AABB, leaf painter order (runtime)             | 06     | lib    |
| `bsp/query`              | Node-tree oracle queries and BSP tree viewer helpers                | 04-05  | lib    |
| `ui/bsp_layout_2d`       | Tidy 2D diagram layout of the node tree (pure math, tested)         | 04     | lib    |
| `ui/bsp_tree`            | "BSP tree" diagram and "BSP tree options" (zoom, compact, rotate)   | 04     | lib    |
| `view/view_collide`      | Standing player box, FPV slide, and unstick                         | 05     | lib    |
| `bsp_compile_leaf`       | Solid leaf-tree compiler (planes in nodes, polygons in leaves)      | 06     | exists |
| `portal/build`           | Initial portal per node, clip to tree, duplicates                   | 07-08  | lib    |
| `pvs/set`                | Per-leaf visibility bit matrix (placeholder all-ones in 07)         | 07, 10 | lib    |
| `pvs_calc`               | One-way portals, anti-penumbra, clipped recursive vis, RLE PVS      | 09-10  | exists |
| `pvs/encode_rle`         | Zero-run-length (de)compression of leaf PVS sets                    | 06, 10 | lib    |
| `bsp/leaf_tree`          | Solid leaf-tree types: plane-only nodes, child links, leaves        | 06     | lib    |
| `cull/frustum`           | Frustum planes, AABB vs frustum                                     | 11     | lib    |
| `world/io`               | Save / load the compiled world                                      | 11     | lib    |
| `world_validate`         | Sealed-geometry and illegal-geometry checks                         | 11     | exists |
| `csg_brush`              | Convex brush volumes (faces, bounds, transform, own tree)           | 13     | exists |
| `csg_clip`               | Tree clipper: union / intersection / difference                     | 13     | exists |
| `csg_world`              | Scripted rooms/corridors from brush CSG                             | 13     | exists |
| `render_world`           | Per-leaf draw ranges and colors; draw PVS-visible leaves            | 06-07  | exists |
| `bsp/pick`               | Mouse ray, nearest front face, owning node (tree window annotation) | 04     | lib    |
| `render_overlay`         | Highlight meshes: plane, face, region outline, AABB, frustum        | 04     | exists |
| `view/view_aux`          | Dockable Earth-only second view of the main draw set                | 04     | lib    |
| `view/annotation_colors` | Shared overlay RGB defaults, live colors, and lift / outline widths | 04     | lib    |
| `render/sky`             | Procedural space sky: stars, nebula, ringed planet, sun             | 02     | lib    |
| `ui/nav_cursor`          | Orbit / pan cursor glyphs and pivot marker for Earth navigation     | 02     | lib    |
| `ui/earth_nav`           | Earth-mode mouse / keyboard routing for the main view (after ImGui) | 02     | lib    |
| `ui/viewer_ui`           | Shared viewer input, menus, and Camera / Render / World chrome      | 02     | lib    |
| `ui/viewer_world`        | Shared World counts, Node BSP, Leaf BSP, and CSG pane widgets       | 04     | lib    |

## Threading rules

- **Render thread only** touches WebGPU and ImGui (`main`, `renderer`, `render_world`; CPU overlays in `<render/overlay.h>`). Keep this forever.
- Compilers and the PVS calculator are pure CPU; they may use worker threads on native. WASM builds use no pthreads (see [_dual-target.md](../../agents/reproduce/_dual-target.md)).

## Platform split

Each tutorial folder serves native and WASM; differences sit behind `#ifdef __EMSCRIPTEN__` and CMake conditionals. See [_dual-target.md](../../agents/reproduce/_dual-target.md).

## Project layout

One root `CMakeLists.txt` defines `pvs_add_tutorial(<dir> <target> ...)`; each call makes an executable (`tutNN.cpp` plus the lesson `.cpp` files) and a `<target>_tests` executable that links the lesson `.obj` files. Compiler code stays testable without a window or GPU, and the CPU sources compile once. The application is `quake-tech` from `src/`, plus `quake-tech_tests` that links the `quake-tech` objects. ImGui builds once into the native static library `quake-tech-imgui`. Shared headers live under `quake-tech-lib/include/<kind>/`; `hal/` is the Hardware Abstraction Layer (`#include <hal/wgpu_app.h>`, `namespace qt::hal`). A tutorial is a copy of the previous one plus the new work.

## Related

- [main.md](main.md), [renderer.md](renderer.md), [view_collide.md](view_collide.md), [cull_frustum.md](cull_frustum.md), [world_io.md](world_io.md), [world_validate.md](world_validate.md), [csg_bool.md](csg_bool.md), [csg_brush.md](csg_brush.md), [csg_clip.md](csg_clip.md), [csg_world.md](csg_world.md) — module pages for what exists.
- [plans/bsp-pipeline.md](plans/bsp-pipeline.md), [plans/csg-clipper.md](plans/csg-clipper.md) — open decisions for the compile/render pipeline.