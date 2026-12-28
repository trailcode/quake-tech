# Reproduce (behavior match)

Construction playbook for a developer + AI agent to build the **pvs** pipeline phase by phase from this scaffold (or from an empty tree).

This is **not** day-to-day edit guidance. For that, use root [AGENTS.md](../../AGENTS.md) and [agents/README.md](../README.md).

Human lessons (same phase ladder, teaching voice): [docs/tutorials/](../../docs/tutorials/).

## Goal

**Behavior match:** at each phase, the app and library should do what the phase's **Verify** section says, on **both native Windows and Emscripten/WASM**.

| Match                          | Required?                                                                                 |
| ------------------------------ | ----------------------------------------------------------------------------------------- |
| Phase Verify checklists        | Yes                                                                                       |
| Native **and** WASM each phase | Yes - see [_dual-target.md](_dual-target.md)                                              |
| Tests named in the phase       | Yes (native gtest)                                                                        |
| File names, APIs, WGSL text    | No - prefer [architecture.md](../../src/doc/architecture.md) module names when convenient |

Use [src/doc/architecture.md](../../src/doc/architecture.md) as the preferred design reference to reduce drift; diverge only when it still passes the phase gate.

## Roles

| Role  | Does                                                                        |
| ----- | --------------------------------------------------------------------------- |
| Human | Opens one phase chat, pastes the Prompt, runs native + WASM Verify, commits |
| Agent | Implements only that phase scope on **both** targets; stops at the gate     |

**One phase per agent chat.** Carry forward only the Freeze / Handoff notes.

Prompt **Goal** lists match the lesson **You will build** / **Concepts** shape: a named module, API, or term ends with a colon; each point is its own nested bullet ([_lesson-template.md](../../docs/tutorials/_lesson-template.md)).

## How to run

1. Read [00-overview.md](00-overview.md) and [_dual-target.md](_dual-target.md) once.
2. Open a new agent session.
3. Paste the **Prompt** block from the next unfinished phase file.
4. Human runs **Verify** (native build/tests + WASM build/manual).
5. Only then start the next phase.

If a gate fails on either target, stay on that phase.

## Phase index

| Phase | File                                                       | Outcome                                                   |
| ----- | ---------------------------------------------------------- | --------------------------------------------------------- |
| 00    | [00-overview.md](00-overview.md)                           | Rules, stack, dual-target done definition                 |
| -     | [_dual-target.md](_dual-target.md)                         | Native + WASM verify template (every phase)               |
| 01    | [01-scaffold.md](01-scaffold.md)                           | Window, WebGPU, ImGui (native + WASM)                     |
| 02    | [02-camera-polygons.md](02-camera-polygons.md)             | Depth buffer, fly camera, polygon-soup viewer             |
| 03    | [03-bsp-node-theory.md](03-bsp-node-theory.md)             | Planes, classification, polygon splitting                 |
| 04    | [04-bsp-node-compiler.md](04-bsp-node-compiler.md)         | Solid node tree, splitter choice, painter's draw          |
| 05    | [05-player-collision.md](05-player-collision.md)           | Standing-box collision, FPV slide, unstick                |
| 06    | [06-bsp-leaf-compiler.md](06-bsp-leaf-compiler.md)         | Leaf types, RLE codec, solid leaf compiler, per-leaf draw |
| 07    | [07-portal-generation.md](07-portal-generation.md)         | Camera leaf, PVS-driven draw, initial portals             |
| 08    | [08-portal-clipping.md](08-portal-clipping.md)             | Clipped, de-duplicated leaf-to-leaf portals               |
| 09    | [09-pvs-theory.md](09-pvs-theory.md)                       | One-way portals, anti-penumbra, initial vis               |
| 10    | [10-pvs-calculator.md](10-pvs-calculator.md)               | Real per-leaf PVS, compressed, rendered                   |
| 11    | [11-culling-io-validation.md](11-culling-io-validation.md) | Frustum cull, save/load, sealed + legal geometry          |
| 12    | [12-csg-theory.md](12-csg-theory.md)                       | CSG boolean logic and fixtures                            |
| 13    | [13-csg-brushes.md](13-csg-brushes.md)                     | Brushes, clipper, world built from brushes                |

## Always-on conventions (every phase)

Load when writing C++:

- [_dual-target.md](_dual-target.md)
- [ascii-source.md](../conventions/ascii-source.md)
- [file-naming.md](../conventions/file-naming.md)
- [docs/code_style.md](../../docs/code_style.md)
- Native build: [windows-build.md](../conventions/windows-build.md) (VS 2026 / v145)

Do not commit or push from the agent ([AGENTS.md](../../AGENTS.md)).
