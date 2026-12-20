# User-facing documentation sync

Use this when you add or change **user-visible** behavior (UI, settings, shortcuts, build/run steps users follow).

Style rules live in **[docs/doc_style.md](../../docs/doc_style.md)**. This file is the **what to update** checklist for agents and contributors.

## When to update docs

Update user docs in the **same PR / branch** as the code when you **add or change** anything that affects:

- **ImGui panels**, menus, or demo toggles users interact with
- **Keyboard shortcuts**, tooltips, or window titles
- **Build / run** steps (native or Emscripten) documented for this project
- **World / level file formats** and compiler tool options (BSP, portals, PVS, CSG) once they exist
- **WebGPU / WASM** requirements that users must satisfy (emsdk version, browser support)

Skip user-guide updates for internal-only refactors (naming, line endings in `src/`, private helpers) unless behavior or documented commands change.

## Files to check

| Change type                         | Primary docs                                                       |
| ----------------------------------- | ------------------------------------------------------------------ |
| Build, run, scaffold, tech stack    | Root `README.md`                                                   |
| Module layout / compile+render flow | `src/doc/architecture.md` (`arch`) + matching `src/doc/<stem>.md`  |
| Agent / contributor conventions     | `agents/README.md`, relevant `agents/conventions/`                 |
| Guided rebuild lessons              | `docs/tutorials/` (and matching `agents/reproduce/` gate if split) |
| User-facing Markdown style          | `docs/doc_style.md`                                                |
| C++ style for contributors          | `docs/code_style.md`                                               |
| Notable user-facing fix or feature  | `CHANGELOG.md` under `[Unreleased]` (if present)                   |

## Minimum checklist

When changing something users see or follow:

- [ ] `README.md` (or other listed guides) matches on-screen labels and documented commands
- [ ] Build/run snippets still work for native and/or WASM as claimed
- [ ] `CHANGELOG.md` `[Unreleased]` entry when the change is user-visible (if the file exists)
- [ ] Optional: `agents/drafts/issues/` or `agents/drafts/prs/` draft lists doc files in **Test plan** / **Files touched**

## Related

- Markdown tables: [markdown-tables.md](markdown-tables.md)
- Issue/PR drafts: [github-drafts.md](github-drafts.md)
