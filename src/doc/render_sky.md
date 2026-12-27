# `render/sky` (`quake-tech-lib/include/render/sky.h`, `quake-tech-lib/src/sky.cpp`, lessons 02+)

Procedural space backdrop. There are no textures: a fullscreen triangle at the far plane turns each pixel into a world direction (inverse view-projection) and the fragment shader shades that direction.

## Layers

| Layer  | How                                                                                                |
| ------ | -------------------------------------------------------------------------------------------------- |
| Base   | Near-black blue, lifted toward a galactic band (plane normal `(0.30, -0.40, 0.85)`)                |
| Nebula | Three warped fbm fields tinted teal, magenta, and ember; dust lanes darken part of the gas         |
| Stars  | Four jittered-cell layers on a sphere shell, warm-to-cool tint, denser inside the band             |
| Sun    | Hot disc plus corona in direction `(-0.75, -0.10, 0.55)`                                           |
| Planet | Ray-sphere in direction space: banded gas giant, atmosphere rim, tilted ring with a gap and shadow |
| Moon   | Small grey sphere lit by the same sun                                                              |

A soft shoulder (`c / (1 + 0.25 c)`) keeps bright stars from clipping.

## API

| Member                        | Purpose                                                                                |
| ----------------------------- | -------------------------------------------------------------------------------------- |
| `init(device, format, error)` | Pipeline and two uniform banks; `Renderer::draw_sky` calls it on first use             |
| `draw(pass, view_proj, bank)` | Draw into a pass with a `Depth32Float` attachment; no depth write; no-op when disabled |
| `options` (`Sky_options`)     | `enabled`, `star_brightness`, `nebula`, `planet` (planet, moon, and sun)               |

World up is +Z, so the galactic band and planet sit in a fixed place in the sky whatever the camera does. Depth stays at the clear value (far), so SSAO treats sky pixels as background. The **Render** pane shows the **Clear** RGB picker only while **Space sky** is off.
