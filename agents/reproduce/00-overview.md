# 00 - Overview (behavior match)

Read once before phase 01. Do not implement code in the overview chat.

## Product (target behavior)

A pipeline for **Quake-like worlds**: polygons or CSG brushes are compiled into a solid-leaf BSP tree, portals are generated, a per-leaf Potential Visibility Set is calculated offline, and a WebGPU renderer draws only what the PVS and view frustum allow. **Native Windows and Emscripten/WASM** from the first phase onward.

Phases cover the library, the test world, and the debug viewer. The application is the `quake-tech` target in `src/`.

User-facing truth: root [README.md](../../README.md).

Pipeline (preferred shape): compile (BSP -> portals -> PVS -> save) offline on the CPU; at runtime load -> find leaf -> PVS -> frustum cull -> draw. See [architecture.md](../../src/doc/architecture.md).

## Dual target (non-negotiable)

Every phase Verify includes **native and WASM** for that phase's behavior. Shared rules: [_dual-target.md](_dual-target.md).

Do not "finish native then port to WASM" at the end; keep one source tree per tutorial and platform backends from phase 01.

## Code layout (snapshot per tutorial)

Each phase with a tutorial project is a **self-contained snapshot** in `tuts/NN_name/` (own `main.cpp`, sources, and `tests/`). Phase N starts as a copy of phase N-1's folder, then adds the phase's work; never edit an earlier phase's folder to add a later phase's feature. Drop any test file that is unchanged from an earlier lesson. The root `CMakeLists.txt` is the **only** CMake file: add one `pvs_add_tutorial(NN_name tutNN_name DOC ... [DEFS ...])` line for the new folder. It creates the executable `tutNN_name`, a `tutNN_name_cpu` object library of the CPU sources, and, if `tests/` exists, `tutNN_name_tests`.

**Cross-phase UX stays in every snapshot.** Each new folder keeps the earlier phases' viewer behavior: **maximized window on the primary monitor** (native; WASM sizes to the screen), fly camera, mouse capture with Esc to release, the Doom / Quake arrow-key controls, and the **crosshair at the viewport center while the mouse is captured** (introduced in phase 02). A viewer-level fix or improvement (like the crosshair or maximized window) is applied to every existing snapshot that has the feature, not only the newest one, and the matching lesson and `agents/reproduce/` gate get the same one-line update. Snapshots otherwise stay frozen.

Phases 04 and later below still say `src/` in their prompts. For a lesson rebuild, read that as "the new `tuts/NN_name/` folder". The application sources live in `src/`.

## Stack (lock these; do not reinvent)

| Piece                             | Source                                                                          |
| --------------------------------- | ------------------------------------------------------------------------------- |
| C++20, CMake                      | Root `CMakeLists.txt` patterns                                                  |
| Dear ImGui + GLFW/WebGPU backends | Vendored `third_party/imgui/`                                                   |
| GLM                               | `third_party/glm/`                                                              |
| stb_image                         | `third_party/stb/`                                                              |
| GLFW (MSVC)                       | NuGet via CMake                                                                 |
| WebGPU                            | FetchContent WebGPU-distribution (`WGPU` / `DAWN` native; emdawnwebgpu on WASM) |
| Tests                             | Google Test **native only** (`tutNN_..._tests` / `ctest`)                       |

No LERC, SQLite, or HTTP stack: this project has no streamed data. World files are local (native filesystem, WASM `--preload-file`).

## Definition of done (whole playbook)

- Native Release builds with VS 2026; `ctest` Release passes for every suite covered by the phases.
- WASM Release builds with emsdk; localhost `tutNN_name.html` shows the same worlds with the same visible-leaf counts as native (minus native-only items like gtest).
- The compiler library has no WebGPU/GLFW dependency and is covered by tests.
- A scripted brush world compiles, portals, PVS-culls, saves, loads, and renders.
- Both targets stay green after every phase.

## Anti-drift rules

- Prefer flat tutorial folders (and a flat `src/` later) and file stems from [file-naming.md](../conventions/file-naming.md) (`bsp_*`, `portal_*`, `pvs_*`, `cull_*`, `csg_*`, `world_*`).
- GPU and ImGui only on the render thread. Compilers are pure CPU.
- One phase scope only; no premature PVS or CSG in early phases, but **do** keep WASM building.
- Behavior over identical names; prefer clear modern C++20 / GLM / WebGPU code over matching any external reference.
- Conservative PVS: never omit a leaf that is visible.

## Oracle vs greenfield

| Situation                      | Use                                                           |
| ------------------------------ | ------------------------------------------------------------- |
| Rebuilding beside this repo    | Read the listed `src/doc/` pages; reuse fixtures and tests    |
| Empty tree / no earlier phases | Follow README + these phases; write equivalent tests per gate |

Reference test file: [tests/smoke_test.cpp](../../tests/smoke_test.cpp). Phase gates name suites (`Geometry`, `Bsp`, `BspLeaf`, `Portals`, `Pvs`, `Cull`, `WorldIo`, `Validate`, `Csg`); greenfield agents add equivalent coverage.

## Next

Start [01-scaffold.md](01-scaffold.md) in a new chat.
