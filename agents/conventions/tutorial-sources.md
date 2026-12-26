# Tutorial and app sources

Edit the real files next to `tutNN.cpp` (tutorials) or `src/main.cpp` (the application). Do not open or edit anything under `build/_vs_src_mirror/`.

## Where the files live

- Tutorial lesson sources: `tuts/NN_name/` beside that lesson's `tutNN.cpp` (including `geom/*.cpp`). Lesson 03 is `tuts/03_bsp_node_theory/tut03.cpp`.
- Application sources: `src/` beside `src/main.cpp`.
- Shared library copies: `quake-tech-lib/`.

Visual Studio lists the lesson and app `.cpp` files on the viewer project. Those listings must be the real paths above, not a build-tree mirror. Native tests link the viewer `.obj` files.

## Two copies

The lesson that introduces or last changes a module keeps a local copy. Later lessons and `src/` use the `quake-tech-lib` copy in `namespace qt`.

When both copies exist, keep them in sync. They can differ a little: the tutorial snapshot stays unqualified and self-contained, and the library copy uses `namespace qt` and the shared include paths.

A behavior fix that belongs to both copies goes into both files.

## `tutNN.cpp` includes

Organize a tutorial entry the way `tuts/05_bsp_leaf_theory/tut05.cpp` does. Keep the set of headers the file already needs; change grouping, comments, and order.

1. Borrowed `quake-tech-lib` headers, in lesson order. One blank-line-separated group per introducing lesson. Align trailing `// lesson NN` comments in that file. Sort the `<>` includes in each group alphabetically by path. Put the pick header (`<bsp/pick.h>` or `"bsp_pick.h"`) before `<ui/earth_pick.h>`: `earth_pick.h` uses `Bsp_pick_ray` at parse time. When the pick header is quoted, place `<ui/earth_pick.h>` immediately after it.
2. Shared viewer glue with no lesson comment: `<platform/wgpu_app.h>`, `<view/viewer_glue.h>`, and from lesson 07 `<view/leaf_skeleton.h>`. Sort that `<>` block alphabetically.
3. This snapshot's local quoted headers (the modules this lesson still stores), then `"imgui.h"` and `"imgui_impl_wgpu.h"` in the same block.
4. Standard library, then GLFW / WebGPU, then GLM, then the existing platform `#ifdef` includes. Sort each of those `<>` blocks alphabetically.

A module this lesson introduces or last changes stays a quoted local include. Later lessons take the library copy with the lesson comment.
