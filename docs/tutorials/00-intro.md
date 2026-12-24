# 00 - Intro

## Goal

Know what you are building, how the tutorials relate to the agent playbook, and what "done" means for each lesson.

## Why

Quake-style engines draw large indoor worlds quickly because most of the work is done **before** the game runs: a compiler sorts the level geometry into a BSP tree, finds the openings (portals) between convex rooms, and precomputes which rooms can possibly see which. At runtime the renderer only has to find the camera's room and draw what that room's visibility set allows. Building the pipeline in order teaches why each stage exists without drowning in all of it at once.

## What `tuts` is

The repo keeps three related trees straight on purpose:

| Path                  | Role                                                                                                                                                                                                                                                            |
| --------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **`tuts/NN_name/`**   | A **frozen snapshot** of the codebase at the end of lesson *NN*: its own `main.cpp`, lesson sources, and `tests/`. Lesson *N* starts as a copy of lesson *N-1*'s folder plus the new work. CMake target `tutNN_name` (and `tutNN_name_tests` when tests exist). |
| **`docs/tutorials/`** | The **lesson writeups** you are reading now (goals, steps, checklists). Same ladder as [agents/reproduce/](../../agents/reproduce/).                                                                                                                            |
| **`src/`**            | The **full application** (`quake-tech`): everything the tutorials accumulate, in one place.                                                                                                                                                                     |

Do not treat `src/doc/` as a tutorial; it documents the current app. When a lesson says "the reference code lives in …", it means the matching folder under **`tuts/`**, not `src/`.

## You will learn

- What each stage produces: tree, portals, PVS, culling, saved world, CSG brushes
- **Native + WASM every lesson** (not a final port)
- Lesson gates (automated tests plus a manual check on both targets)
- Where reference docs live (`README`, `src/doc/`, `agents/reproduce/`)

## Concepts

| Concept                        | Meaning                                                                                                                                                                                                                                                                                                                                                      |
| ------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Plane / polygon classification | Every BSP decision is "which side of this plane is that point, polygon, bound box on?"                                                                                                                                                                                                                                                                       |
| BSP tree                       | Recursive splitting of space by planes taken from the level's own polygons                                                                                                                                                                                                                                                                                   |
| Solid vs empty space           | A *solid* tree knows whether any point is inside a wall; a PVS needs this                                                                                                                                                                                                                                                                                    |
| Leaf                           | A convex region of empty space; leaves are the unit of visibility                                                                                                                                                                                                                                                                                            |
| Portal                         | The opening polygon where two leaves meet                                                                                                                                                                                                                                                                                                                    |
| PVS                            | Per leaf, the set of leaves that might be visible from anywhere inside it, computed offline                                                                                                                                                                                                                                                                  |
| Brush                          | Quake's unit of solid geometry: a **convex** polyhedron (intersection of half-spaces). Walls, floors, and scenery are brushes; concave shapes are several brushes. A QBSP-style compiler turns brushes into BSP faces and collision. Early lessons use a hand-listed polygon soup (empty-front / solid-back); lessons 12-13 make brushes the authored input. |
| CSG                            | Building sealed worlds by combining brushes with union, intersection, and difference (e.g. carve a doorway). Liquids, clip, triggers, and hints are out of scope.                                                                                                                                                                                            |
| Compile vs render              | The compiler is CPU-only and testable; only the renderer touches WebGPU                                                                                                                                                                                                                                                                                      |
| Render thread                  | The only place that touches WebGPU / ImGui                                                                                                                                                                                                                                                                                                                   |

Read: [architecture.md](../../src/doc/architecture.md) (skim), [_dual-target.md](../../agents/reproduce/_dual-target.md), [README.md](../../README.md).

## Steps

1. Skim the root README (status, tech stack, native + Emscripten build).
2. Skim [agents/reproduce/00-overview.md](../../agents/reproduce/00-overview.md) and [_dual-target.md](../../agents/reproduce/_dual-target.md).
3. Confirm VS 2026 / CMake / NuGet **and** emsdk.

## Check yourself

- [ ] You can explain in one sentence why a PVS is computed offline
- [ ] You know the native generator is `Visual Studio 18 2026` and WASM uses `emcmake`
- [ ] You know GPU work stays on the render thread and compiler code never includes WebGPU
- [ ] You will verify **both** targets each lesson

## Common mistakes

- Starting at portals or PVS before the tree compiler is trustworthy
- Finishing native, then "adding WASM later"
- Treating `src/doc/` as a tutorial (it is current-code reference)
- Letting an agent jump multiple phases in one chat

## Stretch

Sketch a top-down room with three walls on paper and split it by hand with one wall's plane. Which polygons straddle? That drawing is lesson 03.

## Agent shortcut

[agents/reproduce/00-overview.md](../../agents/reproduce/00-overview.md) (read-only)

## Next

[01-scaffold.md](01-scaffold.md)
