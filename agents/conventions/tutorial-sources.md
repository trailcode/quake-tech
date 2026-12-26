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
