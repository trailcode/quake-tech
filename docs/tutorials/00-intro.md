# 00 - Intro

## Goal

Know what you are building, how the tutorials relate to the agent playbook, and what "done" means for each lesson.

## Why

Quake-style engines draw large indoor worlds quickly because most of the work is done **before** the game runs: a compiler sorts the level geometry into a BSP tree, finds the openings (portals) between convex rooms, and precomputes which rooms can possibly see which. At runtime the renderer only has to find the camera's room and draw what that room's visibility set allows. Building the pipeline in order teaches why each stage exists without drowning in all of it at once.

## You will learn

- What each stage produces: tree, portals, PVS, culling, saved world, CSG brushes
- **Native + WASM every lesson** (not a final port)
- Lesson gates (automated tests plus a manual check on both targets)
- Where reference docs live (`README`, `src/doc/`, `agents/reproduce/`)

## Concepts

- **Plane / polygon classification** - every BSP decision is "which side of this plane is that point or polygon on?"
- **BSP tree** - recursive splitting of space by planes taken from the level's own polygons
- **Solid vs empty space** - a *solid* tree knows whether any point is inside a wall; a PVS needs this
- **Leaf** - a convex region of empty space; leaves are the unit of visibility
- **Portal** - the opening polygon where two leaves meet
- **PVS** - per leaf, the set of leaves that might be visible from anywhere inside it, computed offline
- **Brush** - Quake's unit of solid geometry: a **convex** polyhedron, the intersection of four or more half-spaces (planes). Walls, floors, and static scenery are brushes; concave shapes are several brushes side by side. Editors never ship brushes to the game: a compiler (QBSP-style) turns them into the visible faces and collision data in the BSP. Early lessons hand-list those faces as a polygon soup that already obeys empty-front / solid-back; lessons 12-13 make brushes the authored input.
- **CSG** - building sealed worlds by combining brushes with union, intersection, and difference (carve a doorway out of a wall brush). Special Quake brush kinds (liquids, clip, triggers, hints) are out of scope here.
- **Compile vs render** - the compiler is CPU-only and testable; only the renderer touches WebGPU
- **Render thread** - the only place that touches WebGPU / ImGui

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
