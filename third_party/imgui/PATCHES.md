# Dear ImGui local patches

Vendored Dear ImGui (see `IMGUI_VERSION.txt`).

## Emscripten HiDPI (physical pixels)

Applied from [imgui#7519 comment](https://github.com/ocornut/imgui/issues/7519#issuecomment-2629628233)
(`ImGui_ImplGlfw_OnCanvasSizeChange` in `imgui_impl_glfw.cpp`):

- Read CSS size via `emscripten_get_element_css_size`
- Multiply by `emscripten_get_device_pixel_ratio()`
- Set canvas element size and GLFW window to the physical-pixel size

This keeps rendering at 100% effective DPI (sharp fonts) on HiDPI displays under Emscripten
**only when using the embedded GLFW port** (`-sUSE_GLFW=3` / `EMSCRIPTEN_USE_EMBEDDED_GLFW3`).

This template links with **`--use-port=contrib.glfw3`**. That path does **not** use the
physical-pixel resize patch; `InstallEmscriptenCallbacks` only makes the canvas resizable.
`DisplaySize` stays in CSS pixels and `DisplayFramebufferScale` carries DPR, so app code
should keep `style.FontScaleDpi = 1` on Emscripten (do not multiply by `devicePixelRatio`).
