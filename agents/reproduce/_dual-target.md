# Dual target (native + WASM)

**Every phase** must keep both targets working for that phase's behavior. Do not defer Emscripten to a final "WASM phase."

| Target | Configure / build                                                               | Run                                                       | Tests                         |
| ------ | ------------------------------------------------------------------------------- | --------------------------------------------------------- | ----------------------------- |
| Native | `cmake -S . -B build -G "Visual Studio 18 2026" -A x64` then `--config Release` | `.\build\Release\tutNN_name.exe`                          | `ctest` / `tutNN_name_tests`  |
| WASM   | `emcmake cmake -S . -B build-em -G Ninja -DCMAKE_BUILD_TYPE=Release` + build    | Serve `build-em`; open `tutNN_name.html` on **localhost** | Not built (gtest native-only) |

emsdk: root [README.md](../../README.md) (Emscripten >= 4.0.10). Secure context required for WebGPU.

## Platform split (lock early)

| Concern       | Native                            | WASM                                                             |
| ------------- | --------------------------------- | ---------------------------------------------------------------- |
| WebGPU        | wgpu-native or Dawn               | emdawnwebgpu                                                     |
| Window        | GLFW (NuGet on MSVC)              | Emscripten / contrib GLFW                                        |
| Level / data  | Files via `std::filesystem`       | `--preload-file` into the virtual FS                             |
| Session       | `<exe>.imgui.ini` next to the exe | ImGui ini off; `localStorage` for small state                    |
| Present       | `wgpuSurfacePresent`              | Browser compositor                                               |
| Heavy compile | Same code, may use `std::thread`  | Same code, **no pthreads**; keep it on one thread or in a Worker |

The BSP / portal / PVS compilers are plain CPU code with **no GPU or window dependency**: they sit in their own files with no WebGPU / GLFW / ImGui includes (`tutNN.cpp` and `renderer.*` are the only GPU-facing files), are unit-tested natively, and run in both targets. PVS calculation is expensive; prefer compiling offline natively and loading the result, and keep any in-browser compile limited to small levels (see [src/doc/plans/bsp-pipeline.md](../../src/doc/plans/bsp-pipeline.md)).

See [architecture.md](../../src/doc/architecture.md) for the module map.

## Per-phase rule

1. Implement behind `#ifdef` / CMake conditionals as needed so **one** source tree per tutorial serves both.
2. Verify **native** (build + tests when applicable + manual).
3. Verify **WASM** (build + manual for whatever that phase added: window, camera, world draw, PVS culling, etc.).
4. Do not start the next phase if either target regresses.
