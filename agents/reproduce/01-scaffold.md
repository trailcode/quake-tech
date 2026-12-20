# 01 - Scaffold

**Outcome:** Native and WASM apps open, clear WebGPU, draw the triangle, show ImGui; native CMake + test binary exist.

## Prompt

```text
You are working on pvs (BSP / PVS worlds). This chat is PHASE 01 only.

Read first:
- agents/reproduce/00-overview.md
- agents/reproduce/_dual-target.md
- agents/reproduce/01-scaffold.md
- agents/conventions/windows-build.md
- Root README.md build section (native + Emscripten)

Goal:
- One CMake file (root CMakeLists.txt), C++20, serving BOTH targets. Code goes in tutorials/01_scaffold/ (main.cpp, renderer.*, tests/); CMake target tut01_scaffold, tests tut01_scaffold_tests. Native window starts maximized on the primary monitor (WASM sizes to the screen).
- Root CMakeLists.txt defines pvs_add_tutorial(<dir> <target> [DOC ...] [DEFS ...]) and a shared static library quake-tech_imgui (ImGui sources + GLFW/WebGPU/GLM paths and defines)
- Native: VS generator "Visual Studio 18 2026" x64; GLFW + WebGPU-distribution; present via wgpuSurfacePresent
- WASM: emcmake + Ninja; emdawnwebgpu; HTML shell; serve on localhost
- Dear ImGui (vendored third_party/imgui with GLFW + WebGPU backends) on both
- Clear color each frame; triangle drawn through Renderer
- Google Test target on native only; at least a trivial passing test
- ASCII-only comments/strings in src/, tests/, and tutorials/; snake_case stems (kind_detail)

Out of scope: camera, polygons, BSP.

Stop when native AND WASM Verify pass. Do not start phase 02. Do not git commit/push.
```

## Scope

| In                                               | Out                      |
| ------------------------------------------------ | ------------------------ |
| `CMakeLists.txt`, dual-target main loop          | camera, polygons, BSP    |
| Vendored ImGui/GLM/stb + WebGPU FetchContent     | file formats             |
| Native test executable stub                      | feature tests            |

## Preferred reading

- [_dual-target.md](_dual-target.md)
- [windows-build.md](../conventions/windows-build.md)
- Root [README.md](../../README.md) (Tech stack / Build / Emscripten)
- [src/doc/main.md](../../src/doc/main.md), [src/doc/renderer.md](../../src/doc/renderer.md)

## Verify (native)

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
.\build\Release\tut01_scaffold.exe
ctest --test-dir build -C Release -R tut01 --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] Window opens; clear color + triangle; ImGui visible; closes cleanly

## Verify (WASM)

```powershell
. C:\src\emsdk\emsdk_env.ps1
emcmake cmake -S . -B build-em -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-em
python -m http.server 8000 --directory build-em
```

Open http://localhost:8000/tut01_scaffold.html

- [ ] Page loads WebGPU; triangle + ImGui visible in browser

## Freeze

- Generator / toolset native: VS 2026 / v145
- Dual-target CMake from here on
- Render-thread ownership of GPU (keep forever)
- Layout: one self-contained folder per tutorial; the test executable compiles the tutorial's sources minus `main.cpp`
- Root `CMakeLists.txt` stays the only CMake file

## Handoff

Phase 02 adds a depth buffer, a fly camera, and a polygon viewer; both targets must still build and run.
