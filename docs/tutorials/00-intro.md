# 00 - Intro

## Goal

Know what you are building, how the tutorials relate to the agent playbook, and what "done" means for each lesson.

## Why

Quake-style engines draw large indoor worlds quickly because most of the work is done **before** the game runs: a compiler sorts the level geometry into a BSP tree, finds the openings (portals) between convex rooms, and precomputes which rooms can possibly see which. At runtime the renderer only has to find the camera's room and draw what that room's visibility set allows. Building the pipeline in order teaches why each stage exists without drowning in all of it at once.

## What `tuts` is

The repo keeps three related trees straight on purpose:

| Path              | Role                                                             |
| ----------------- | ---------------------------------------------------------------- |
| `tuts/NN_name/`   | Frozen snapshot of lesson *NN* code (CMake target `tutNN_name`)  |
| `docs/tutorials/` | Lesson writeups you are reading now (goals, steps, checklists)   |
| `src/`            | Full application `quake-tech` (everything accumulated, one tree) |

- **`tuts/`** — End-of-lesson snapshot: `tutNN.cpp`, lesson sources, and `tests/`. Lesson *N* starts as a copy of lesson *N-1*'s folder plus the new work. Drop any test file that is unchanged from an earlier lesson. When tests exist, CMake also builds `tutNN_name_tests`.
- **`docs/tutorials/`** — Same ladder as [agents/reproduce/](../../agents/reproduce/) (human voice here, implementable gates there).
- **`src/`** — Not a lesson folder; the living app you extend after the ladder.

Do not treat `src/doc/` as a tutorial; it documents the current app. When a lesson says "the reference code lives in …", it means the matching folder under `tuts/`, not `src/`.

## You will learn

- What each stage produces: tree, portals, PVS, culling, saved world, CSG brushes
- **Native + WASM every lesson** (not a final port)
- Lesson gates (automated tests plus a manual check on both targets)
- Where reference docs live (`README`, `src/doc/`, `agents/reproduce/`)

## Concepts

Vocabulary for the compile path and the viewer (short index; detail in later lessons):

| Concept                        | Summary                                                          |
| ------------------------------ | ---------------------------------------------------------------- |
| Plane / polygon classification | Which side of a plane a point or polygon lies on                 |
| BSP tree                       | Recursive space split using planes from the level geometry       |
| Solid vs empty space           | Solid tree answers "inside a wall?"; PVS needs that distinction  |
| Leaf                           | Convex empty region; unit of visibility                          |
| Portal                         | Opening polygon between two leaves                               |
| PVS                            | Per-leaf offline set of leaves that might be visible             |
| Brush                          | Convex solid (half-space intersection); Quake authoring unit     |
| CSG                            | Union, intersection, difference on brushes to build sealed space |
| Compile vs render              | CPU-only compiler; GPU only in the renderer                      |
| Render thread                  | The only thread that may use WebGPU and ImGui                    |

- **Brush:**
  - Walls, floors, and scenery
  - Concave shapes are several brushes side by side
  - Editors ship compiled faces, not brushes: a QBSP-style compiler emits BSP polygons and collision
  - Lessons 02-11 use a hand-listed polygon soup (empty in front of every face, solid behind)
  - Lessons 12-13 make brushes the input
- **CSG:**
  - Combine brushes to seal a world (for example difference to carve a doorway)
  - Liquids, clip, triggers, and hints are out of scope in this ladder
- **Pipeline order:**
  - Tree, then portals, then PVS offline
  - At runtime find the camera leaf and draw that leaf's PVS (then frustum cull in lesson 11)
  - Skim [architecture.md](../../src/doc/architecture.md), [_dual-target.md](../../agents/reproduce/_dual-target.md), and [README.md](../../README.md)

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
