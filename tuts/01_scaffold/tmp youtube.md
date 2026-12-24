# tmp youtube: 01 Scaffold

Temporary video plan. Not part of the lesson docs.

## New concept

This is the host every later lesson runs on: a window, a WebGPU device and surface, Dear ImGui drawn on top of the scene, and a frame loop. It must run the same way natively and in the browser (WASM). Nothing here is about BSP yet.

## On screen

- Native `tut01_scaffold.exe` window: colored triangle and the **pvs** panel
- **pvs** panel: **Rotation** slider, **Clear** color, frame time / FPS line
- **View** menu: **ImGui Demo**
- Browser page `tut01_scaffold.html` showing the same thing
- A terminal with the build and `ctest` output

## Shot list

1. Show the configure and build commands from the lesson (`cmake -S . -B build -G "Visual Studio 18 2026" -A x64`, then `cmake --build build --config Release`).
2. Start `.\build\Release\tut01_scaffold.exe`. Hold on the triangle and the **pvs** panel for a moment.
3. Drag **Rotation**: the triangle turns.
4. Change **Clear**: the background color changes.
5. Open **View > ImGui Demo** and close it again.
6. Resize the window: the triangle and panel stay correct.
7. Dock the **pvs** panel to a window edge (docking is on).
8. Run `ctest --test-dir build -C Release --output-on-failure` and show the passing tests.
9. Serve the WASM build (`python -m http.server 8000 --directory build-em`) and open `http://localhost:8000/tut01_scaffold.html`. Repeat steps 3-5 there.

## New compared with 00

Lesson 00 is only reading. This is the first running program: a GPU-drawn triangle plus an ImGui panel, on both targets.

## Setup

- Native: `.\build\Release\tut01_scaffold.exe` from the repo root
- WASM: `build-em` served over localhost (not `file://`, not a LAN IP)
- There is no world yet, only the triangle

## Could confuse viewers

- The triangle is a toolchain smoke test, not a room. Say so.
- The WASM page fails from `file://`. If the browser step is shown, serve it.
- `build-em` has no `tut01_scaffold.html` right now (only `tut04` onward), so build the WASM target before recording that shot.
