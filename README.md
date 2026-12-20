# pvs

Generation and rendering of Quake-like worlds with **BSP trees** and **Potential Visibility Sets (PVS)**: **CMake**, **Dear ImGui**, **WebGPU**, **GLM**. Native Windows is the primary target; the same sources also build to WebAssembly.

Same tech stack and agent rules as [flightsim](https://github.com/trailcode/flightsim).

## Status

**Tutorials 01-13 have code** under [tutorials/](tutorials/), one project each (see [Tutorial projects](#tutorial-projects)). Tutorial 02 opens a window and flies a camera (free mouse: Google Earth-style LMB orbit, RMB pan, wheel/W/S zoom toward the orbit pivot; **Camera mode** dropdown (or double-click) for FPV mouse look and WASD; arrow keys work like Doom or Quake with Alt to strafe, Page Up / Page Down to look, End to level; Shift to go faster, Esc to leave FPV; a crosshair marks the center while the mouse is captured) through a hardcoded two-room test world with a depth buffer, back-face culling, a headlamp (per-pixel light at the camera) and a world-space grid, each with a toggle. Tutorial 03 adds planes, polygon classification, and polygon splitting, with a debug view that cuts the world by a plane and tints the pieces by side. Tutorial 04 compiles the test world into a solid node BSP tree and draws it in painter's (back-to-front) order, with tree stats, a balance-weight slider, wall collision, a line-of-sight readout, an **Aux view** pane (View menu; Google Earth orbit of the same draw set, no FPV; **Camera frustum** checkbox draws the main camera clip volume in that pane only), an **Annotation colors** pane (View menu) to pick overlay colors, and a **BSP tree** window (View menu) that draws the tree as a diagram: the camera's path, which nodes face the camera, and hover (or click to pin) a node to light up its polygons in 3D and draw its splitting plane as a translucent quad (Esc frees the mouse). With the mouse free, pointing at a wall or floor highlights that face (pink fill, white outline) and rings the node that owns it in the tree window. A green standing AABB around the camera (0.25 m XY, taller in Z with the eyes near the top) matches the collision probe and draws through walls in Aux view. Tutorial 05 adds the solid leaf tree's types and a PVS run-length codec; its viewer matches tutorial 04. Tutorial 06 adds the solid leaf compiler: the viewer draws the leaf tree by default (one draw per leaf, depth test on, no sorting), with a "Color by leaf" debug view; collision and the line-of-sight readout use the leaf tree, and the node tree stays as the oracle. The node highlights from tutorial 04 work in the leaf view too. Tutorials 06-08 can lock the current leaf/PVS render set with **L** (collision off while locked; checkbox in the panel). Native viewers persist ImGui window layout (`imgui.ini`) and GUI settings (`viewer.ini`) next to the exe. Tutorial 07 draws through a placeholder PVS (every leaf sees every leaf; standing in solid space draws nothing), shows the camera leaf id, and debug-draws an oversized portal quad on every leaf-tree node plane. Tutorial 08 clips those portals to the real openings between empty leaves, removes duplicates, and shows per-leaf portal connectivity. Tutorial 09 builds one-way portals, anti-penumbra planes, initial visibility, and an unclipped flood that feeds a conservative PVS into the leaf view (real clipping arrives in lesson 10). Tutorial 10 writes the clipped per-leaf PVS. Tutorial 11 frustum-culls those leaves, saves/loads a versioned `.pvsb` world (File menu), and reports unsealed or illegal geometry. A **Portal frustum cull** checkbox can drop leaves whose portals all miss the view cone (the camera leaf still draws). Tutorial 12 records CSG union / intersection / difference rules and box fixtures. Its viewer is a flat floor and that solid: a **CSG** panel reports fragment counts. It does not show the hub, BSP tree, portals, or PVS. Tutorial 13 adds brushes and the BSP tree clipper. The viewer is the lesson 11 walk path on a scripted rooms-and-corridors world built from those brushes: compile, portals, PVS, frustum cull, save/load, and validation. **Rebuild CSG world** regenerates that level and shows timings. Tutorial 12 stays the flat-floor CSG fixture view. The application is `pvs` in `src/`: it generates a seeded random rooms world from brushes (**Rooms**, **Seed**, **Generate CSG world**, **New seed**), compiles the solid-leaf tree, portals, and PVS, then walks that world with the lesson 11 cull path. **SSAO** (default on) darkens contacts from the depth buffer; radius, bias, and strength are adjustable while it is on. **Aux view** can draw **Hidden leaves** the main camera is not drawing, in one adjustable transparent color. Save/load uses `data/test_world.pvsb`. Tutorials stay frozen snapshots of each lesson.

## Tutorials

[docs/tutorials/](docs/tutorials/) is a guided build of a Quake-style BSP / PVS pipeline, one lesson at a time. Presenter notes for the running viewers: [docs/tutorials/demos.md](docs/tutorials/demos.md).

| Stage        | Lessons | You build                                                            |
| ------------ | ------- | -------------------------------------------------------------------- |
| Foundations  | 00-02   | Toolchain, window + WebGPU + ImGui, fly camera, polygon viewer       |
| BSP trees    | 03-06   | Node trees, then solid leaf trees (the form PVS needs)               |
| Portals, PVS | 07-11   | Portals, PVS calculator, frustum culling, save/load, sealed geometry |
| CSG          | 12-13   | Constructive solid geometry for building worlds from brushes         |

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

Requires CMake, **Visual Studio 2026** (generator `Visual Studio 18 2026`, toolset v145; install under `...\Microsoft Visual Studio\18\...`), a C++20 compiler, and `nuget` on PATH for GLFW (`choco install nuget.commandline`). Open the `.sln` in VS 2026 (not VS 2022) or build with `cmake --build`; VS 2022 MSBuild fails on v145 with MSB8020. See [windows-build.md](agents/conventions/windows-build.md).

There is one `CMakeLists.txt`, the application projects `pvs` / `pvs_tests`, and one Visual Studio project per tutorial (plus a `_tests` project for tutorials that have unit tests). Building the solution builds them all.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release

# Run the application
.\build\Release\pvs.exe

# Run a tutorial
.\build\Release\tut01_scaffold.exe
.\build\Release\tut02_camera_polygons.exe
.\build\Release\tut03_bsp_node_theory.exe
.\build\Release\tut04_bsp_node_compiler.exe
.\build\Release\tut05_bsp_leaf_theory.exe
.\build\Release\tut06_bsp_leaf_compiler.exe
.\build\Release\tut07_portal_generation.exe
.\build\Release\tut09_pvs_theory.exe
.\build\Release\tut10_pvs_calculator.exe

# Tests (all tutorials; test names are prefixed with the tutorial target)
ctest --test-dir build -C Release --output-on-failure
# or one tutorial's tests directly
.\build\Release\tut04_bsp_node_compiler_tests.exe
.\build\Release\tut05_bsp_leaf_theory_tests.exe
.\build\Release\tut06_bsp_leaf_compiler_tests.exe
.\build\Release\tut07_portal_generation_tests.exe
.\build\Release\tut09_pvs_theory_tests.exe
.\build\Release\tut10_pvs_calculator_tests.exe
.\build\Release\pvs_tests.exe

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

Open **http://localhost:8000/pvs.html** (or `tut01_scaffold.html` ... `tut13_csg_brushes.html`; the generated pages, `emcc` fills in the shell). Use a browser with WebGPU enabled (recent Chrome/Edge). The Wasm link uses **ASYNCIFY** so emdawn `WaitAny` can resolve `requestAdapter` / `requestDevice`.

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
scripts/          format-src.* (clang-format); check-nonascii-src.* (ASCII check; see docs/code_style.md)
src/              Application sources (`pvs` / `pvs.html`)
src/doc/          Developer module notes (overview `architecture.md` / `arch`)
src/doc/plans/    Open technical plans (see that folder's README)
tests/            Application unit tests (`pvs_tests`)
tutorials/        One folder per tutorial: the lesson's code, self-contained (see below)
third_party/      imgui, glm, stb
web/shell.html    Emscripten HTML shell template (used via --shell-file)
```

### Application

`src/` is the `pvs` executable (WASM: `pvs.html`). Unit tests: `pvs_tests`. The viewer starts in the first generated room looking `+X`. **Rooms** (1-8), **Seed**, **Generate CSG world**, and **New seed** rebuild the layout, recompile, and respawn the camera. The same seed and room count rebuild the same world. The **SSAO** checkbox (default on) darkens corners and contacts. **SSAO radius (m)**, **SSAO bias (m)**, and **SSAO strength** appear while it is on. Native `viewer.ini` stores `ssao`, `ssao_radius_m`, `ssao_bias_m`, and `ssao_strength`. **Aux view** **Hidden leaves** (default off) draws leaves the main camera is not drawing as one transparent color (default blue); the color picker and **Alpha** slider sit in that pane.

### Tutorial projects

Each tutorial is a self-contained snapshot of the code at the end of that lesson, so you can diff lesson N against N-1. A tutorial folder has its own `main.cpp`, its sources, and a `tests/` subfolder. `CMakeLists.txt` globs each folder, so adding a file needs no CMake edit (re-run the build).

| Folder                            | Executable                | Tests                           | Lesson                                       |
| --------------------------------- | ------------------------- | ------------------------------- | -------------------------------------------- |
| `tutorials/01_scaffold/`          | `tut01_scaffold`          | `tut01_scaffold_tests`          | [01](docs/tutorials/01-scaffold.md)          |
| `tutorials/02_camera_polygons/`   | `tut02_camera_polygons`   | `tut02_camera_polygons_tests`   | [02](docs/tutorials/02-camera-polygons.md)   |
| `tutorials/03_bsp_node_theory/`   | `tut03_bsp_node_theory`   | `tut03_bsp_node_theory_tests`   | [03](docs/tutorials/03-bsp-node-theory.md)   |
| `tutorials/04_bsp_node_compiler/` | `tut04_bsp_node_compiler` | `tut04_bsp_node_compiler_tests` | [04](docs/tutorials/04-bsp-node-compiler.md) |
| `tutorials/05_bsp_leaf_theory/`   | `tut05_bsp_leaf_theory`   | `tut05_bsp_leaf_theory_tests`   | [05](docs/tutorials/05-bsp-leaf-theory.md)   |
| `tutorials/06_bsp_leaf_compiler/` | `tut06_bsp_leaf_compiler` | `tut06_bsp_leaf_compiler_tests` | [06](docs/tutorials/06-bsp-leaf-compiler.md) |
| `tutorials/07_portal_generation/` | `tut07_portal_generation` | `tut07_portal_generation_tests` | [07](docs/tutorials/07-portal-generation.md) |
| `tutorials/08_portal_clipping/`   | `tut08_portal_clipping`   | `tut08_portal_clipping_tests`   | [08](docs/tutorials/08-portal-clipping.md)   |
| `tutorials/09_pvs_theory/`        | `tut09_pvs_theory`        | `tut09_pvs_theory_tests`        | [09](docs/tutorials/09-pvs-theory.md)        |
| `tutorials/10_pvs_calculator/`    | `tut10_pvs_calculator`    | `tut10_pvs_calculator_tests`    | [10](docs/tutorials/10-pvs-calculator.md)    |
| `tutorials/11_culling_io_validation/` | `tut11_culling_io_validation` | `tut11_culling_io_validation_tests` | [11](docs/tutorials/11-culling-io-validation.md) |
| `tutorials/12_csg_theory/`            | `tut12_csg_theory`            | `tut12_csg_theory_tests`            | [12](docs/tutorials/12-csg-theory.md)            |
| `tutorials/13_csg_brushes/`           | `tut13_csg_brushes`           | `tut13_csg_brushes_tests`           | [13](docs/tutorials/13-csg-brushes.md)           |

Shared pieces: `pvs_imgui` (Dear ImGui plus GLFW, WebGPU, and GLM include paths and defines, built once) and `pvs_docs` (the `agents/`, `docs/` except each lesson `.md`, `src/doc/`, and `scripts/` files, for Solution Explorer). In Visual Studio the tutorial exe projects sit in a `tutorials` folder and the `_tests` projects sit in a `tests` folder. Each of those projects puts `.h` and `.cpp` files in a `src` filter. The lesson `.md` sits at the project root.

Architecture (planned modules, compile and render pipeline): [src/doc/architecture.md](src/doc/architecture.md) (`arch`).

Agent entry point: [agents.md](agents.md).
