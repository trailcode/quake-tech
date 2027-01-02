# Agent Instructions

Pointer for AI coding assistants. Details live in [agents/README.md](agents/README.md).

**Precedence:** user instructions > nested AGENTS.md > this file.

## Git (hard rule)

- **Only the user** may `git commit` or `git push`. Agents must never commit or push (even if asked). Leave changes in the working tree / stage for the user, or prepare a suggested commit message without running commit/push.

## Always (editing code)

- [agents/conventions/ascii-source.md](agents/conventions/ascii-source.md) for `src/`, `tests/`, `tuts/`, `quake-tech-lib/`
- [agents/conventions/file-naming.md](agents/conventions/file-naming.md) for `src/` / `tests/` / `tuts/` stems (`kind_detail`)
- [agents/conventions/tutorial-sources.md](agents/conventions/tutorial-sources.md) — edit `tuts/NN_name/` next to `tutNN.cpp` and `src/` next to `src/main.cpp`, not `build/_vs_src_mirror/`. Keep a lesson copy and the `quake-tech-lib` copy in sync; they can differ a little. `tutNN.cpp` includes follow the contiguous sorted `<>` layout in that file (`tut06.cpp` is the reference).
- [docs/code_style.md](docs/code_style.md) for C++ style (happy-path `if` first; skip with early `continue`, no `else continue`)

- After creating or editing C++ (`src/`, `tests/`, `tuts/`, `quake-tech-lib/`): `python scripts/format_cpp.py <touched paths>` then `python scripts/agent_check.py --style <touched paths>` (ASCII; vertical rhythm / if-initializer / sorted `<>` includes for C++). Fix every style finding on lines you wrote or touched, including inside lambdas, before reporting done. Pre-existing findings elsewhere in the file may be left. See [agents/conventions/cpp-format.md](agents/conventions/cpp-format.md).
- After editing Markdown tables only: `python scripts/agent_check.py --style <touched paths>`.
- Temporary helper scripts (PowerShell, Python, and similar) go in the workspace, for example `build/agent-scratch/`. Delete them when the check that needed them is done. Do not write them outside the workspace.

## When needed

- Greenfield / agent rebuild (behavior match): [agents/reproduce/](agents/reproduce/) — not for day-to-day edits
- Human rebuild tutorials (BSP / PVS lessons): [docs/tutorials/](docs/tutorials/) — **You will build** and **Concepts** use nested bullets after each `module:` / term ([_lesson-template.md](docs/tutorials/_lesson-template.md)); same **You will build** shape in [agents/reproduce/](agents/reproduce/) Prompt Goal lists
- Windows native configure/build: [agents/conventions/windows-build.md](agents/conventions/windows-build.md) — **VS 2026** (`Visual Studio 18 2026`, toolset v145)
- Module / architecture notes: [src/doc/architecture.md](src/doc/architecture.md) (`arch`) — then `src/doc/<stem>.md` matching the files you edit
- Technical plans: [src/doc/plans/](src/doc/plans/) — open design / next-pass notes (not module reference; not GitHub drafts)
- User-visible / README changes: [agents/conventions/user-docs-sync.md](agents/conventions/user-docs-sync.md)
- Lesson screenshots (README Lessons table, lesson headers): [agents/conventions/user-docs-sync.md](agents/conventions/user-docs-sync.md#lesson-screenshots)
- Tutorial concept diagrams (shared look, light and dark): [agents/conventions/tutorial-diagrams.md](agents/conventions/tutorial-diagrams.md)
- WASM links and the website tutorials list: [agents/conventions/user-docs-sync.md](agents/conventions/user-docs-sync.md#wasm-links-and-the-website-list)
- Markdown tables (align for source + preview): [agents/conventions/markdown-tables.md](agents/conventions/markdown-tables.md)
- Issue/PR drafts: [agents/drafts/](agents/drafts/) — [github-drafts.md](agents/conventions/github-drafts.md)
- Open work context: one file under [agents/drafts/](agents/drafts/) if relevant

**Token budget:** [agents/conventions/token-lean.md](agents/conventions/token-lean.md)

IDE-specific rules stay out of the repo (see `agents/conventions/token-lean.md`).
