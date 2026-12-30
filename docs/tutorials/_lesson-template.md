# Lesson template (for authors)

Copy this structure when turning a stub into a full lesson. Do **not** paste agent Prompt blocks into the teaching body.

## Goal

One sentence.

## Why

1-2 short paragraphs. Link deeper docs; do not duplicate `src/doc/` wholesale.

## You will build

- `module/name`:
  - One deliverable in that module
  - Another deliverable
- A single-item bullet stays one line (no colon list)

## Concepts

- **Term:**
  - One idea
  - Another idea
- A single-item bullet stays one line (no colon list)

Diagrams, formulas, tables. Concept diagrams follow [tutorial-diagrams.md](../../agents/conventions/tutorial-diagrams.md). *Stub -> fill after implementation.*

## Steps

Numbered human-sized steps (add types -> test -> implement -> run). Snippets OK; avoid dumping whole files. Fence each snippet with its language (`cpp`, `powershell`, or `text`).

## Check yourself

Native build/test + manual checklist **and** WASM build/manual for the same behavior (see [agents/reproduce/_dual-target.md](../../agents/reproduce/_dual-target.md)).
## Common mistakes

3-6 bullets from real failures.

## Stretch

Optional work that the next lesson must not require.

## Agent shortcut

Link to the matching `agents/reproduce/NN-….md` only.
