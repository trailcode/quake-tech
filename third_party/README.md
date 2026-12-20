# Third-party sources

| Tree | Notes |
|------|--------|
| `imgui/` | Vendored Dear ImGui (docking) with GLFW + WebGPU backends. See `IMGUI_VERSION.txt` and `PATCHES.md` (Emscripten HiDPI). |
| `glm/` | Header-only math library. |

WebGPU itself is fetched at configure time via CMake FetchContent ([WebGPU-distribution](https://github.com/eliemichel/WebGPU-distribution)).
