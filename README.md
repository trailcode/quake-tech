# quake-tech

Generation and rendering of Quake-like worlds with **BSP trees** and **Potential Visibility Sets (PVS)**: **CMake**, **Dear ImGui**, **WebGPU**, **GLM**. Native Windows is the primary target; the same sources also build to WebAssembly.

Same tech stack and agent rules as [flightsim](https://github.com/trailcode/flightsim).

## Status

Tutorials 01-13 have code under [tuts/](tuts/), one project each (see [Tutorial projects](#tutorial-projects)). The application `quake-tech` in `src/` is the newest build. Tutorials stay frozen snapshots of their lesson; viewer improvements are copied into every snapshot that has the feature.

### Lessons

| Lesson                                                                 | Screenshot                                                                                                 | Adds                                                                                                                     |
| ---------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| [01 scaffold](docs/tutorials/01-scaffold.md)                           | <img src="docs/images/01-scaffold.png" alt="01 scaffold screenshot" width="230">                           | Window, WebGPU, ImGui, clear color                                                                                       |
| [02 camera_polygons](docs/tutorials/02-camera-polygons.md)             | <img src="docs/images/02-camera-polygons.png" alt="02 camera_polygons screenshot" width="230">             | Fly camera, two-room test world, depth buffer, back-face culling, headlamp, grid                                         |
| [03 bsp_node_theory](docs/tutorials/03-bsp-node-theory.md)             | <img src="docs/images/03-bsp-node-theory.png" alt="03 bsp_node_theory screenshot" width="233">             | Planes, polygon classification and splitting, a plane-cut debug view                                                     |
| [04 bsp_node_compiler](docs/tutorials/04-bsp-node-compiler.md)         | <img src="docs/images/04-bsp-node-compiler.png" alt="04 bsp_node_compiler screenshot" width="288">         | Solid node BSP tree in painter's order, stats, line of sight, face picking, Aux view, BSP tree window, Annotation colors |
| [05 player_collision](docs/tutorials/05-player-collision.md)           | <img src="docs/images/05-player-collision.png" alt="05 player_collision screenshot" width="288">           | Standing box vs solid space, FPV wall slide, unstick on FPV entry, Aux player AABB                                       |
| [06 bsp_leaf_compiler](docs/tutorials/06-bsp-leaf-compiler.md)         | <img src="docs/images/06-bsp-leaf-compiler.png" alt="06 bsp_leaf_compiler screenshot" width="230">         | Leaf types, RLE codec, solid leaf compiler; leaf view, Color by leaf, lock render set (L)                                |
| [07 portal_generation](docs/tutorials/07-portal-generation.md)         | <img src="docs/images/07-portal-generation.png" alt="07 portal_generation screenshot" width="230">         | Placeholder PVS, camera leaf id, oversized portal quads                                                                  |
| [08 portal_clipping](docs/tutorials/08-portal-clipping.md)             | <img src="docs/images/08-portal-clipping.png" alt="08 portal_clipping screenshot" width="230">             | Portals clipped to the real openings, per-leaf connectivity                                                              |
| [09 pvs_theory](docs/tutorials/09-pvs-theory.md)                       | <img src="docs/images/09-pvs-theory.png" alt="09 pvs_theory screenshot" width="230">                       | One-way portals, anti-penumbra planes, initial visibility, conservative PVS                                              |
| [10 pvs_calculator](docs/tutorials/10-pvs-calculator.md)               | <img src="docs/images/10-pvs-calculator.png" alt="10 pvs_calculator screenshot" width="230">               | Clipped per-leaf PVS                                                                                                     |
| [11 culling_io_validation](docs/tutorials/11-culling-io-validation.md) | <img src="docs/images/11-culling-io-validation.png" alt="11 culling_io_validation screenshot" width="230"> | Frustum and portal-frustum culling, save/load of `.pvsb` worlds, sealed/legal validation                                 |
| [12 csg_theory](docs/tutorials/12-csg-theory.md)                       | <img src="docs/images/12-csg-theory.png" alt="12 csg_theory screenshot" width="230">                       | CSG union / intersection / difference rules and box fixtures (flat-floor viewer)                                         |
| [13 csg_brushes](docs/tutorials/13-csg-brushes.md)                     | <img src="docs/images/13-csg-brushes.png" alt="13 csg_brushes screenshot" width="230">                     | Brushes and the BSP tree clipper; the lesson 11 walk path on a scripted rooms-and-corridors world                        |

### Application (`quake-tech`)

[<img src="docs/images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/quake-tech.html)

- Generates a seeded random rooms world from CSG brushes (**Rooms**, **Seed**, **Generate CSG world**, **New seed**), compiles the solid-leaf tree, portals, and PVS, then walks it with the lesson 11 cull path. **Build node oracle** compiles the lesson 04 node tree when you need it (BSP tree Node geom, painter's-order draw, or that button).
- **SSAO** (default on) darkens contacts from the depth buffer in the main view and the Aux view; radius, bias, and strength are adjustable. Lessons 05+ (except lesson 12) and the app also treat the standing player AABB as an occluder.
- **Aux view** uses the same SSAO as the main view. It can draw **Hidden leaves** the main camera is not drawing, in one adjustable transparent color, with optional **Hidden leaf outlines**. **Camera frustum** is on/off in that pane; fill, wireframe, and alpha are in **Annotation colors**. RMB pans by grabbing the point under the cursor (leaf mesh in the application; a miss uses the world AABB floor plane).
- Portals draw as a screen door (dithered opaque pixels, no sorting); opacity, cell size, and pattern are in **Annotation colors**.
- A procedural **space sky** (stars, nebula, ringed planet, moon, sun) replaces the clear color in every viewer from lesson 02 on; **Render** pane toggles it.
- Save/load uses `data/test_world.pvsb`. Native viewers keep window layout (`<exe>.imgui.ini`) next to the exe. From lesson 04, settings (`<exe>.ini`) are stored the same way, one file per tutorial or the app.

### Viewer controls

- **Earth** (free mouse): LMB orbits around the point under the cursor (an orbit icon and a pivot marker show while dragging), RMB pans, wheel or W/S zooms toward the pivot. In **Aux view**, RMB keeps the grabbed world point under the cursor.
- **FPV**: double-click the view or set **Camera mode**; mouse look and WASD, Shift to go faster, Esc to leave. A crosshair marks the center.
- Arrow keys work like Doom or Quake: Up/Down move, Left/Right turn, Alt strafes, Page Up / Page Down look, End levels the view.
- **Collide with walls** (lessons 05+) slides the camera along walls in FPV. Entering FPV moves the standing body out if Earth left it overlapping a floor, ceiling, or wall.
- **L** locks the current PVS render set (lessons 06+); collision is off while locked.

### Panes

Each pane is its own window; the **View** menu shows or hides it.

| Pane              | Holds                                                                                                                                                       |
| ----------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Camera            | Position, yaw/pitch, Earth/FPV mode, fly speed, field of view, look sensitivity, collide with walls, orbit pivot, key help                                  |
| Render            | Back-face culling, wireframe, headlamp, grid, SSAO, space sky controls; clear color only when space sky is off                                              |
| World             | Frame time and mesh counts; save/load and sealed/legal status (lesson 11+)                                                                                  |
| Node BSP          | Balance weight, node stats, painter's order, depth test, camera solid/empty (lessons 04+)                                                                   |
| Leaf BSP          | Draw the leaf tree, Color by leaf, leaf stats, camera leaf; lesson 06 lock (L)                                                                              |
| CSG               | Fixture controls (lesson 12); brush rebuild and compile timings (lesson 13); generator (app)                                                                |
| Split plane       | Plane-cut debug view: splitter, offset, flip, front / back / on counts (lesson 03)                                                                          |
| Portals & PVS     | Portal overlays and counts, PVS visibility and lock (L), debug portal, compile/cull stats, portal frustum cull (lessons 07+, full app)                      |
| Aux view          | Outside orbit of the same draw set; back-face culling (default on), camera frustum, hidden leaves, active portals (04+)                                     |
| BSP tree          | Tree diagram with the camera path and hover/pin highlights (lessons 04+)                                                                                    |
| BSP tree options  | Zoom, Compact (default 0.75), Rotate CCW (default on), Unpin, Solid S annotate (lessons 04+)                                                                |
| Annotation colors | Overlay colors; frustum fill, wireframe, and alpha; highlight glow; portal edge thickness; portal screen door opacity, cell size, and pattern (lessons 07+) |

## Tutorials

[docs/tutorials/](docs/tutorials/) is a guided build of a Quake-style BSP / PVS pipeline, one lesson at a time. Presenter notes for the running viewers: [docs/tutorials/demos.md](docs/tutorials/demos.md).

| Stage        | Lessons | You build                                                                |
| ------------ | ------- | ------------------------------------------------------------------------ |
| Foundations  | 00-02   | Toolchain, window + WebGPU + ImGui, fly camera, polygon viewer           |
| BSP trees    | 03-06   | Node trees, player collision, then solid leaf trees (the form PVS needs) |
| Portals, PVS | 07-11   | Portals, PVS calculator, frustum culling, save/load, sealed geometry     |
| CSG          | 12-13   | Constructive solid geometry for building worlds from brushes             |

Agents rebuilding a lesson use the matching phase in [agents/reproduce/](agents/reproduce/).

## Tech stack

| Piece                               | Location                                                              |
| ----------------------------------- | --------------------------------------------------------------------- |
| Dear ImGui (+ GLFW/WebGPU backends) | `third_party/imgui/` (vendored copy)                                  |
| GLM                                 | `third_party/glm/`                                                    |
| stb_image                           | `third_party/stb/`                                                    |
| GLFW (native)                       | NuGet via CMake (MSVC)                                                |
| WebGPU                              | FetchContent -> WebGPU-distribution (`WGPU` default, optional `DAWN`) |
| Google Test (native)                | FetchContent -> one `tutNN_..._tests` per tutorial                    |

### ImGui Emscripten HiDPI patch

`third_party/imgui/imgui_impl_glfw.cpp` includes the physical-pixel canvas sizing from
[imgui#7519](https://github.com/ocornut/imgui/issues/7519#issuecomment-2629628233).
Details: `third_party/imgui/PATCHES.md`.

## Native build (Windows / MSVC)

Requires CMake, **Visual Studio 2026** (generator `Visual Studio 18 2026`, toolset v145; install under `...\Microsoft Visual Studio\18\...`), a C++20 compiler, and `nuget` on PATH for GLFW (`choco install nuget.commandline`). Open `build/quake-tech.sln` in VS 2026 (not VS 2022) or build with `cmake --build`; VS 2022 MSBuild fails on v145 with MSB8020. See [windows-build.md](agents/conventions/windows-build.md).

There is one `CMakeLists.txt`, the application projects `quake-tech` / `quake-tech_tests`, and one Visual Studio project per tutorial (plus a `_tests` project for tutorials that have unit tests). CPU sources compile on the tutorial or app executable; the matching `_tests` project links those `.obj` files, so the sources compile once. Building the solution builds them all.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release

# Run the application
.\build\Release\quake-tech.exe

# Run a tutorial
.\build\Release\tut01_scaffold.exe
.\build\Release\tut02_camera_polygons.exe
.\build\Release\tut03_bsp_node_theory.exe
.\build\Release\tut04_bsp_node_compiler.exe
.\build\Release\tut05_player_collision.exe
.\build\Release\tut06_bsp_leaf_compiler.exe
.\build\Release\tut07_portal_generation.exe
.\build\Release\tut09_pvs_theory.exe
.\build\Release\tut10_pvs_calculator.exe

# Tests (all tutorials; test names are prefixed with the tutorial target)
ctest --test-dir build -C Release --output-on-failure
# or one tutorial's tests directly
.\build\Release\tut04_bsp_node_compiler_tests.exe
.\build\Release\tut05_player_collision_tests.exe
.\build\Release\tut06_bsp_leaf_compiler_tests.exe
.\build\Release\tut07_portal_generation_tests.exe
.\build\Release\tut09_pvs_theory_tests.exe
.\build\Release\tut10_pvs_calculator_tests.exe
.\build\Release\quake-tech_tests.exe

# Build just one tutorial
cmake --build build --config Release --target tut10_pvs_calculator
```

Optional Dawn backend (better validation messages; slower first configure/build):

```powershell
cmake -S . -B build-dawn -G "Visual Studio 18 2026" -A x64 -DWEBGPU_BACKEND=DAWN
cmake --build build-dawn --config Release
```

## Emscripten build

Uses [emsdk](https://emscripten.org/docs/getting_started/downloads.html). This repo assumes it lives at `C:\src\emsdk`.

**Requires Emscripten >= 4.0.10** (emdawnwebgpu; tested with 6.0.6). If you are on an older SDK:

```powershell
cd C:\src\emsdk
git pull
# emsdk.py needs Python >= 3.10
python .\emsdk.py install latest
.\emsdk activate latest
```

```powershell
# Activate the toolchain (same shell for the rest)
. C:\src\emsdk\emsdk_env.ps1

# Configure + build (Ninja recommended)
emcmake cmake -S . -B build-em -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-em

# Serve the build output (needs a local HTTP server; file:// will not work for Wasm)
python -m http.server 8000 --directory build-em
```

Open **http://localhost:8000/quake-tech.html** (or `tut01_scaffold.html` ... `tut13_csg_brushes.html`; the generated pages, `emcc` fills in the shell). Use a browser with WebGPU enabled (recent Chrome/Edge). The Wasm link uses **ASYNCIFY** so emdawn `WaitAny` can resolve `requestAdapter` / `requestDevice`.

### Remote / LAN access (WebGPU secure context)

WebGPU is only exposed in a [secure context](https://developer.mozilla.org/en-US/docs/Web/Security/Secure_Contexts). That includes `https://...` and **`http://localhost` / `http://127.0.0.1` on the same machine**.

Serving with `python -m http.server` and opening **`http://<your-LAN-IP>:8000/...` from another computer is not a secure context**, so `navigator.gpu` is missing and init fails (often as `_wgpuAdapterGetInfo` / reading `.info` of `undefined` in the console). The HTML shell shows an on-page explanation when that happens.

For testing from another machine, either:

1. **Serve over HTTPS** (self-signed is fine for LAN; accept the certificate warning), or
2. **Chrome/Edge only (dev):** on the *client* machine open `chrome://flags/#unsafely-treat-insecure-origin-as-secure`, add the exact origin (e.g. `http://192.168.1.10:8000`), enable the flag, and relaunch the browser.

Debug (source maps):

```powershell
emcmake cmake -S . -B build-em -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-em
```

Google Test is native-only (not built for Emscripten).

## Layout

```
agents/           AI/contributor conventions, phased rebuild playbook (reproduce/), GitHub drafts
cmake/modules/    FindGLFW3 (native)
data/             Runtime data (`test_world.pvsb` compiled rooms world)
docs/             C++ and Markdown style guides; docs/tutorials/ BSP/PVS lessons
scripts/          format_cpp.py (clang-format); format-src.*; check-nonascii-src.* (see docs/code_style.md)
quake-tech-lib/   Shared static library: `#include <geom/polygon.h>`, `#include <ui/nav_cursor.h>`, and the other shared headers
src/              Application sources (`quake-tech` / `quake-tech.html`)
src/doc/          Developer module notes (overview `architecture.md` / `arch`)
src/doc/plans/    Open technical plans (see that folder's README)
tests/            Application unit tests (`quake-tech_tests`)
tuts/             One folder per tutorial: the lesson's code, self-contained (see below)
third_party/      imgui, glm, stb
web/shell.html    Emscripten HTML shell template (used via --shell-file)
```

### Application

`src/` is the `quake-tech` executable (WASM: `quake-tech.html`). Unit tests: `quake-tech_tests`. The viewer starts in the first generated room looking toward an opening in that room. **Rooms** (1-100, default 25), **Seed**, **Generate CSG world**, and **New seed** rebuild the layout, recompile, and respawn the camera. Generate compiles the leaf tree, portals, and PVS; the lesson 04 node oracle waits until **Build node oracle**, BSP tree Node geom, or painter's-order draw. A progress popup reports placing, carving, compile, and PVS while that runs. **Generator parameters** (room size min/max, hall length min/max, hall width, room height, hall height, and **Depth**: levels 1-10 default 4, level rise, stair chance, step rise and run, stair ceiling: sloped, flat roof, or random) apply on the next generate; with Levels above 1 rooms sit on different floors joined by staircases; **Reset generator** restores defaults. The same parameters, seed, and room count rebuild the same world (50 rooms takes about a minute; 100 rooms takes longer). Stair defaults are a 7 in rise and an 11 in run. The standing box is a 5 ft 9 in player. The **SSAO** checkbox (default on) darkens corners and contacts. **SSAO radius (m)**, **SSAO bias (m)**, and **SSAO strength** appear while it is on. Native `quake-tech.ini` stores `ssao`, `ssao_radius_m`, `ssao_bias_m`, and `ssao_strength`. **Aux view** **Follow player** (default on) pans the pane with the player so the player stays in the same place; `quake-tech.ini` stores `aux_follow_player`. **Aux view** near and far planes follow the world AABB so zooming out does not clip rooms. **Aux view** **Hidden leaves** (default off) draws leaves the main camera is not drawing as one transparent color (default blue); the color picker and **Alpha** slider sit in that pane. With Hidden leaves on, **Hidden leaf outlines** (default off) draws screen-space edges (default 2 px) with a separate color; `quake-tech.ini` stores `aux_show_hidden_leaf_outlines`, `aux_hidden_leaf_outline_color`, and `aux_hidden_leaf_outline_px`. **Camera frustum** in Aux is on/off; **Annotation colors** holds fill RGB, **Frustum fill**, **Frustum wireframe**, and **Frustum alpha** (`aux_show_frustum`, `aux_show_frustum_wireframe`, `aux_show_frustum_fill`, `aux_frustum_alpha`).

### Tutorial projects

Each tutorial is a snapshot of the code at the end of that lesson. A tutorial folder has its own `tutNN.cpp` entry (`tut01.cpp` ... `tut13.cpp`), its sources, and a `tests/` subfolder. Modules stay in the lesson that introduces or changes them. Later lessons include the matching `quake-tech-lib` header (`<geom/polygon.h>`, `<ui/nav_cursor.h>`, `<world/test.h>`, and the rest under `quake-tech-lib/include`) and link `quake-tech-lib`; those includes name the lesson that introduced the header. Tests follow the same rule: a later lesson keeps a test file only when that file is new or changed. An unchanged copy of an earlier lesson's test is omitted. `view_aux` last changed in lesson 13, so lessons 04-13 keep a local copy and the application includes `<view/view_aux.h>`. `CMakeLists.txt` globs each folder, so adding a file needs no CMake edit (re-run the build). The tutorial executable compiles the lesson `.cpp` files. The `_tests` project links those `.obj` files and does not recompile the lesson sources.

| Folder                           | Executable                    | Tests                               | Lesson                                           |
| -------------------------------- | ----------------------------- | ----------------------------------- | ------------------------------------------------ |
| `tuts/01_scaffold/`              | `tut01_scaffold`              | `tut01_scaffold_tests`              | [01](docs/tutorials/01-scaffold.md)              |
| `tuts/02_camera_polygons/`       | `tut02_camera_polygons`       | `tut02_camera_polygons_tests`       | [02](docs/tutorials/02-camera-polygons.md)       |
| `tuts/03_bsp_node_theory/`       | `tut03_bsp_node_theory`       | `tut03_bsp_node_theory_tests`       | [03](docs/tutorials/03-bsp-node-theory.md)       |
| `tuts/04_bsp_node_compiler/`     | `tut04_bsp_node_compiler`     | `tut04_bsp_node_compiler_tests`     | [04](docs/tutorials/04-bsp-node-compiler.md)     |
| `tuts/05_player_collision/`      | `tut05_player_collision`      | `tut05_player_collision_tests`      | [05](docs/tutorials/05-player-collision.md)      |
| `tuts/06_bsp_leaf_compiler/`     | `tut06_bsp_leaf_compiler`     | `tut06_bsp_leaf_compiler_tests`     | [06](docs/tutorials/06-bsp-leaf-compiler.md)     |
| `tuts/07_portal_generation/`     | `tut07_portal_generation`     | `tut07_portal_generation_tests`     | [07](docs/tutorials/07-portal-generation.md)     |
| `tuts/08_portal_clipping/`       | `tut08_portal_clipping`       | `tut08_portal_clipping_tests`       | [08](docs/tutorials/08-portal-clipping.md)       |
| `tuts/09_pvs_theory/`            | `tut09_pvs_theory`            | `tut09_pvs_theory_tests`            | [09](docs/tutorials/09-pvs-theory.md)            |
| `tuts/10_pvs_calculator/`        | `tut10_pvs_calculator`        | `tut10_pvs_calculator_tests`        | [10](docs/tutorials/10-pvs-calculator.md)        |
| `tuts/11_culling_io_validation/` | `tut11_culling_io_validation` | `tut11_culling_io_validation_tests` | [11](docs/tutorials/11-culling-io-validation.md) |
| `tuts/12_csg_theory/`            | `tut12_csg_theory`            | `tut12_csg_theory_tests`            | [12](docs/tutorials/12-csg-theory.md)            |
| `tuts/13_csg_brushes/`           | `tut13_csg_brushes`           | `tut13_csg_brushes_tests`           | [13](docs/tutorials/13-csg-brushes.md)           |

Shared pieces: `quake-tech-imgui` (Dear ImGui plus GLFW, WebGPU, and GLM include paths and defines, built once) and `quake-tech_docs` (the `agents/`, `docs/` except each lesson `.md`, `src/doc/`, and `scripts/` files, for Solution Explorer). In Visual Studio the tutorial exe projects sit in a `tuts` folder and the `_tests` projects sit in a `tests` folder. Lesson `.cpp` files compile on the tutorial exe and show under `src` (and `geom` when that lesson owns them). The `_tests` project links the matching `.obj` files. The lesson `.md` sits at the project root.

Architecture (planned modules, compile and render pipeline): [src/doc/architecture.md](src/doc/architecture.md) (`arch`).

Agent entry point: [agents.md](agents.md).
