# Tutorials (guided rebuild)

Human lessons for building a **BSP / PVS world pipeline** phase by phase: compile polygons into a solid-leaf BSP tree, generate portals, calculate a Potential Visibility Set, and render with it. Quake-style BSP / portals / PVS / CSG in this project's C++20 / GLM / WebGPU idiom. Same ladder as the agent playbook; teaching voice here, implementable gates there.

| Track         | Path                                         | For                          |
| ------------- | -------------------------------------------- | ---------------------------- |
| Tutorials     | This folder                                  | You, learning by building    |
| Agent rebuild | [agents/reproduce/](../../agents/reproduce/) | You + AI implementing a gate |

**Behavior match:** the finished lesson should behave as described in its **Check yourself** on **native and WASM every lesson**.

## How to follow

1. Read [00-intro.md](00-intro.md) and [agents/reproduce/_dual-target.md](../../agents/reproduce/_dual-target.md).
2. Do one lesson at a time; finish **Check yourself** (native **and** WASM) before the next.
3. Write tests before or with the feature (native gtest). Compiler code has no GPU dependency, so it is easy to test.
4. Optional: tag `tutorial/NN-done` after each lesson.
5. Optional agent assist: paste the Prompt from the linked `agents/reproduce/` phase.

## Where the code lives

Each lesson with code has a self-contained snapshot in `tuts/NN_name/` (a copy of the previous lesson plus the new work) and a Visual Studio project `tutNN_name`, plus `tutNN_name_cpu` for the CPU sources and `tutNN_name_tests`. The viewer and the tests both link the `_cpu` objects. A later snapshot keeps a test file only when that file is new or changed. One root `CMakeLists.txt` builds them all; a new lesson adds one `pvs_add_tutorial(...)` line. Lessons 01-13 exist today.

## Lesson index

| Lesson | File                                                       | Builds                                                     |
| ------ | ---------------------------------------------------------- | ---------------------------------------------------------- |
| 00     | [00-intro.md](00-intro.md)                                 | Mental model, dual-target prereqs                          |
| 01     | [01-scaffold.md](01-scaffold.md)                           | Window, WebGPU, ImGui (native + WASM)                      |
| 02     | [02-camera-polygons.md](02-camera-polygons.md)             | Depth buffer, fly camera, polygon-soup viewer              |
| 03     | [03-bsp-node-theory.md](03-bsp-node-theory.md)             | Planes, classification, polygon splitting, solid node idea |
| 04     | [04-bsp-node-compiler.md](04-bsp-node-compiler.md)         | Node tree compiler, splitter choice, back-to-front draw    |
| 05     | [05-bsp-leaf-theory.md](05-bsp-leaf-theory.md)             | Leaf and solid-leaf trees, PVS idea, RLE                   |
| 06     | [06-bsp-leaf-compiler.md](06-bsp-leaf-compiler.md)         | Solid-leaf compiler, per-leaf GPU draw                     |
| 07     | [07-portal-generation.md](07-portal-generation.md)         | Find the leaf, draw its set, initial portals               |
| 08     | [08-portal-clipping.md](08-portal-clipping.md)             | Clip portals to the tree, remove duplicates                |
| 09     | [09-pvs-theory.md](09-pvs-theory.md)                       | Portal flow, anti-penumbra, initial visibility, flood      |
| 10     | [10-pvs-calculator.md](10-pvs-calculator.md)               | Recursive portal visibility, per-leaf PVS output           |
| 11     | [11-culling-io-validation.md](11-culling-io-validation.md) | Frustum culling, save/load, sealed + legal geometry        |
| 12     | [12-csg-theory.md](12-csg-theory.md)                       | Brush idea; union, intersection, difference on solid space |
| 13     | [13-csg-brushes.md](13-csg-brushes.md)                     | Quake-style brushes, tree clipper, scripted brush worlds   |

The ladder stops at lesson 13. The application that consumes this pipeline is the `quake-tech` target in `src/`.

Author note: sections marked *Stub* are placeholders; see [_lesson-template.md](_lesson-template.md).

## Prereqs

- Windows + **Visual Studio 2026** ([windows-build.md](../../agents/conventions/windows-build.md))
- CMake, NuGet on `PATH`
- **emsdk** (>= 4.0.10) from lesson 01 onward ([README](../../README.md) Emscripten)
- Comfortable with C++20 and vector math (dot product, cross product, planes). The BSP lessons lean on the dot product constantly.

## Related

- Dual-target rules: [agents/reproduce/_dual-target.md](../../agents/reproduce/_dual-target.md)
- Presenter notes: [demos.md](demos.md)
- Product / build: [README.md](../../README.md)
- Architecture: [src/doc/architecture.md](../../src/doc/architecture.md)
- Doc style: [doc_style.md](../doc_style.md)
