# 01 - Scaffold

<img src="../images/01-scaffold.png" alt="01 - Scaffold: the triangle drawn by the host application" width="768">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut01_scaffold.html)

## Goal

Build, run, and **understand** the host application every later lesson sits on: a GLFW window, a WebGPU device and surface, Dear ImGui, a clear-and-draw frame loop, and a Google Test target. Verify it on native (VS 2026) and WASM (Emscripten).

## Why

Everything later hangs on a stable host: window, device, surface, main loop, and a place to run tests. BSP and PVS work is mostly pure CPU code, but you will debug it by *looking* at it, so the GPU path must be boring and trustworthy first. Doing native and WASM from the start keeps the platform split (see [_dual-target.md](../../agents/reproduce/_dual-target.md)) honest instead of a late, painful port.

This repo already contains the result: the reference code is in `tutorials/01_scaffold/` and builds as the Visual Studio project **tut01_scaffold** (tests: `tut01_scaffold_tests`). The lesson is a guided read, build, and modify. File paths in the steps below are relative to that folder.

## You will build

- A CMake C++20 project that configures with VS 2026 (`Visual Studio 18 2026`, x64) and with Emscripten
- A running native app: maximized window, clear color, triangle, ImGui panels
- The same app in the browser via WebAssembly
- `tut01_scaffold_tests` with a passing test plus one test you write
- A mental map of the frame loop you will extend for the next 12 lessons

## Prerequisites

| Tool               | Why                                                   | Check                                     |
| ------------------ | ----------------------------------------------------- | ----------------------------------------- |
| Visual Studio 2026 | Native compiler for generator `Visual Studio 18 2026` | Listed under Generators in `cmake --help` |
| CMake >= 3.22      | Build system; must know the VS 2026 generator         | `cmake --version`                         |
| NuGet on `PATH`    | CMake fetches GLFW through it                         | `nuget help`                              |
| Git                | FetchContent clones WebGPU-distribution, googletest   | `git --version`                           |
| emsdk >= 4.0.10    | WASM build (`C:\src\emsdk`)                           | `emcc --version` after `emsdk_env.ps1`    |
| Python >= 3.10     | emsdk and the local web server                        | `python --version`                        |

If `cmake` does not list `Visual Studio 18 2026`, update CMake or fix the VS install before going on. See [windows-build.md](../../agents/conventions/windows-build.md) for the MSB8020 trap (VS 2022 MSBuild cannot build v145 trees).

## Concepts

### The repo at this stage

```
CMakeLists.txt                          the only CMake file (native and Emscripten)
tutorials/01_scaffold/main.cpp          platform + frame loop (no BSP logic ever goes here)
tutorials/01_scaffold/renderer.*        triangle pipeline: the toolchain smoke test
tutorials/01_scaffold/tests/            Google Test, native only
third_party/                            imgui (vendored), glm, stb
web/shell.html                          HTML page template for the WASM build
```

The root `CMakeLists.txt` builds each `tutorials/NN_name/` folder into its own executable (`tut01_scaffold`) and, when the folder has a `tests/` subfolder, a test executable (`tut01_scaffold_tests`) that compiles the same lesson sources without `main.cpp`. Dear ImGui and the GLFW, WebGPU, and GLM settings are shared through the small static library `quake-tech-imgui`. Keeping `main.cpp` thin and everything else in separate files is the seam that lets compiler code (lessons 03-13) be unit-tested without a window or GPU.

### WebGPU object model in one page

| Object              | What it is                                            | Created in                           |
| ------------------- | ----------------------------------------------------- | ------------------------------------ |
| Instance            | Entry point to the WebGPU implementation              | `init_wgpu_`                         |
| Adapter             | A physical GPU / backend                              | `request_adapter_`                   |
| Device              | Logical connection; creates every other resource      | `request_device_`                    |
| Queue               | Where command buffers and buffer writes are submitted | `wgpuDeviceGetQueue`                 |
| Surface             | The window's drawable area                            | `create_wgpu_surface_`               |
| Surface texture     | This frame's back buffer, fetched each frame          | loop: `wgpuSurfaceGetCurrentTexture` |
| Command encoder     | Records passes into a command buffer                  | loop                                 |
| Render pass         | A set of draws into attachments (color, later depth)  | loop                                 |
| Pipeline            | Shader + vertex layout + fixed-function state         | `Renderer::init`                     |
| Buffer / bind group | Vertex data and uniforms the shader reads             | `Renderer::init`                     |

Adapter and device requests are **asynchronous**. Native wgpu-native has no timed `WaitAny`, so the code spins `wgpuInstanceProcessEvents` until the callback fires. Dawn and the browser use `WaitAny`, which in the browser is why the WASM link needs `-sASYNCIFY=1`.

### The frame loop

```
glfwPollEvents
  -> resize the surface if the framebuffer size changed
  -> get the surface texture (handle suboptimal / error status)
  -> ImGui_ImplWGPU_NewFrame, ImGui_ImplGlfw_NewFrame, ImGui::NewFrame
  -> build UI (menu bar, "pvs" panel, optional demo window)
  -> ImGui::Render
  -> begin render pass (clear to the chosen color)
  -> renderer.draw(pass, mvp)            // your scene
  -> ImGui_ImplWGPU_RenderDrawData(pass) // UI on top, same pass
  -> end pass, finish encoder, submit
  -> wgpuSurfacePresent (native only; the browser presents by itself)
  -> release the per-frame objects
```

Two rules fall out of this: **ImGui is drawn last into the same pass as the scene**, and **only this thread touches WebGPU and ImGui** (see [architecture.md](../../src/doc/architecture.md)).

### Native vs WASM differences you can see in `main.cpp`

| Concern   | Native                                                                                              | WASM                                                    |
| --------- | --------------------------------------------------------------------------------------------------- | ------------------------------------------------------- |
| Loop      | `while (!glfwWindowShouldClose)`                                                                    | `EMSCRIPTEN_MAINLOOP_BEGIN/END`                         |
| Surface   | `create_wgpu_surface_` from the HWND                                                                | canvas selector `#canvas`                               |
| Present   | `wgpuSurfacePresent`                                                                                | automatic                                               |
| Font      | Searched on disk (exe dir, `EMGUI_FONT_DIR`)                                                        | `--preload-file` as `/DroidSans.ttf`                    |
| ImGui ini | `imgui.ini` next to the exe (window pos/size); later lessons also write `viewer.ini` for checkboxes | disabled (`io.IniFilename = nullptr`)                   |
| HiDPI     | Content scale from the monitor                                                                      | `main_scale = 1.0`; DPR comes via the framebuffer scale |

### The renderer in one paragraph

`Renderer::init` builds a WGSL shader module, a vertex buffer holding three interleaved vertices (position xyz, color rgb, 24-byte stride), a 64-byte uniform buffer for a `mat4`, a bind group, and a pipeline. `draw` uploads the MVP with `wgpuQueueWriteBuffer` and issues one draw. GLM matrices are column-major, which is exactly what WGSL `mat4x4f` expects, so `&mvp[0][0]` goes straight to the GPU. There is no depth state yet (lesson 02 adds it).

### CMake in one paragraph

`FetchContent` brings in WebGPU-distribution (wgpu-native or Dawn, chosen by `WEBGPU_BACKEND`; forced to emdawnwebgpu under `emcmake`) and googletest. NuGet supplies GLFW on MSVC. Each tutorial folder's `*.cpp` and `*.h` are globbed (`CONFIGURE_DEPENDS`) by the `pvs_add_tutorial()` function in `CMakeLists.txt`, so adding a file there needs no CMake edit, only a re-run of the build. Visual Studio puts each tutorial's `.h` and `.cpp` files in a `src` filter. Tutorial exe projects sit in a `tutorials` folder; `_tests` projects sit in a `tests` folder. The lesson `.md` sits at the project root. Non-compiled folders (`agents/`, `docs/`, `scripts/`, `src/doc/`) belong to a `quake-tech_docs` project so they show up in Solution Explorer.

Depth: [README.md](../../README.md) Tech stack / Build, [main.md](../../src/doc/main.md), [renderer.md](../../src/doc/renderer.md).

## Steps

### 1. Configure and build native

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

The first configure is slow: it downloads GLFW (NuGet), wgpu-native binaries, and googletest.

### 2. Run it and poke at it

```powershell
.\build\Release\tut01_scaffold.exe
```

- Drag the **Rotation** slider: the triangle rotates (a `glm::rotate` feeds the MVP).
- Change **Clear**: the render pass `clearValue` changes.
- Open **View > ImGui Demo**; dock the **pvs** panel into the window edge (docking is enabled).
- Resize the window: the surface is reconfigured in `resize_surface_`.

### 3. Read `main.cpp` in this order

1. `main`: GLFW init, maximized window on the primary monitor with `GLFW_NO_API` (WebGPU draws, not OpenGL).
2. `init_wgpu_`: instance, adapter, device, surface, capabilities, `wgpuSurfaceConfigure`. Note the preferred format is taken from the surface capabilities, and presentation is `Fifo` (vsync).
3. ImGui setup: docking flag, DPI scale, backends, font loading with fallbacks.
4. The loop, matching the diagram above.
5. Shutdown: release everything in reverse order of creation.

Find where each of these is, and write down the line numbers for yourself: you will return to the loop in every lesson.

### 4. Read `renderer.cpp`

Follow one vertex from the C++ array, through the vertex layout (`shaderLocation` 0 and 1), into `vs_main`, out of `fs_main`. Find where the pipeline's color target format comes from (the surface format passed to `init`). Note `CullMode_None` and the missing depth state; keep both in mind for lesson 02.

### 5. Run the tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

Then add a test to `tests/smoke_test.cpp` that fails first, then passes. For example, check that a default-constructed `Renderer` reports the documented default clear color `(0.12, 0.14, 0.18, 1.0)`:

```cpp
TEST(Renderer, DefaultClearColor)
{
  Renderer r;
  EXPECT_EQ(r.get_clear_color(), glm::vec4(0.12f, 0.14f, 0.18f, 1.0f));
}
```

Run it, change the expected value to see it fail, then fix it. Re-run CMake build; the new test is picked up because tests are globbed too.

### 6. Check source conventions

```powershell
.\scripts\check-nonascii-src.ps1
```

Comments and strings in `src/`, `tests/`, and `tutorials/` must be 7-bit ASCII ([ascii-source.md](../../agents/conventions/ascii-source.md)). Also skim [code_style.md](../code_style.md): `m_` members, `snake_case` functions, trailing underscore for file-local helpers, Allman braces.

### 7. Build and run on WASM

```powershell
. C:\src\emsdk\emsdk_env.ps1
emcmake cmake -S . -B build-em -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-em
python -m http.server 8000 --directory build-em
```

Open `http://localhost:8000/tut01_scaffold.html` in a recent Chrome or Edge. It must be `localhost` or `127.0.0.1` (WebGPU needs a secure context). Compare with native: same triangle, same panel, same slider behavior.

### 8. Make three small changes (on both targets)

1. Change the default clear color in `Renderer` and in `main.cpp`'s initial value, rebuild, confirm both targets agree.
2. Add a line to the **pvs** panel showing the surface size (`g_surface_width` x `g_surface_height`) and watch it change on resize.
3. Change one vertex color in `renderer.cpp`; confirm the gradient changes.

Revert (or keep) the changes; none are required by lesson 02.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
.\build\Release\tut01_scaffold.exe
ctest --test-dir build -C Release --output-on-failure
.\scripts\check-nonascii-src.ps1
```

- [ ] Window opens with a colored triangle and the **pvs** ImGui panel
- [ ] **Rotation** and **Clear** respond; **View > ImGui Demo** toggles
- [ ] Resizing keeps the image correct and does not crash
- [ ] App closes cleanly
- [ ] `tut01_scaffold_tests` passes, including the test you added
- [ ] ASCII check reports no hits

**WASM**

- [ ] `http://localhost:8000/tut01_scaffold.html` shows the triangle and ImGui and responds to the controls
- [ ] Console shows no WebGPU errors

**Understanding** (answer without looking)

- [ ] Why does ImGui draw into the same render pass, after the scene?
- [ ] Why does the WASM link need ASYNCIFY?
- [ ] Why does the test executable compile the lesson sources but not `main.cpp`?
- [ ] Which thread may call WebGPU?

## Common mistakes

- Building a VS 2026 tree with VS 2022 MSBuild (MSB8020 / v145)
- Reusing a `build/` folder after changing generators (delete it, then re-configure)
- Opening the WASM page from `file://` or a LAN IP (no secure context, `navigator.gpu` missing)
- Adding a source file and not seeing it: the glob only refreshes when you re-run the build (`cmake --build`); on a stale IDE project, re-configure
- Touching WebGPU from a background thread later (the habit starts here)
- Putting new app logic into `main.cpp`; add separate modules in the tutorial folder instead
- Skipping the WASM build until "the end"

## Stretch

- Configure the optional Dawn backend (`-DWEBGPU_BACKEND=DAWN`, build dir `build-dawn`) and trigger a deliberate WebGPU error (for example a wrong vertex stride) to compare the validation messages with wgpu-native.
- Add a second `ImGui::Begin` panel and dock it.

Neither is needed for later lessons.

## Agent shortcut

[agents/reproduce/01-scaffold.md](../../agents/reproduce/01-scaffold.md)

## Next

[02-camera-polygons.md](02-camera-polygons.md)
