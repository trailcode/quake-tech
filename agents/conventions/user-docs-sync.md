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

| Change type                         | Primary docs                                                                         |
| ----------------------------------- | ------------------------------------------------------------------------------------ |
| Build, run, scaffold, tech stack    | Root `README.md`                                                                     |
| Module layout / compile+render flow | `src/doc/architecture.md` (`arch`) + matching `src/doc/<stem>.md`                    |
| Agent / contributor conventions     | `agents/README.md`, relevant `agents/conventions/`                                   |
| Guided rebuild lessons              | `docs/tutorials/` + `agents/reproduce/` Goal lists (nested `module:` / term bullets) |
| User-facing Markdown style          | `docs/doc_style.md`                                                                  |
| C++ style for contributors          | `docs/code_style.md`                                                                 |
| Notable user-facing fix or feature  | `CHANGELOG.md` under `[Unreleased]` (if present)                                     |

## Minimum checklist

When changing something users see or follow:

- [ ] `README.md` (or other listed guides) matches on-screen labels and documented commands
- [ ] Build/run snippets still work for native and/or WASM as claimed
- [ ] `CHANGELOG.md` `[Unreleased]` entry when the change is user-visible (if the file exists)
- [ ] Optional: `agents/drafts/issues/` or `agents/drafts/prs/` draft lists doc files in **Test plan** / **Files touched**

## Lesson screenshots

Each lesson 01-13 has one screenshot, `docs/images/<lesson>.png` (for example `docs/images/04-bsp-node-compiler.png`). The same picture is also kept as `tuts/<folder>/screenshot.png`.

- The lesson page `docs/tutorials/<lesson>.md` shows it under the title at 50% of its pixel width: `<img src="../images/<lesson>.png" alt="..." width="W">`, where `W` is half the image width.
- The **Lessons** table in the root `README.md` links the lesson title to `docs/tutorials/<lesson>.md` and shows the same file at 15% of its pixel width, in a Screenshot column.
- Always reference the file. Do not save resized copies, so a replaced screenshot shows up in both places.
- When you replace a screenshot, overwrite both `docs/images/<lesson>.png` and `tuts/<folder>/screenshot.png` with the same image, keep the window title bar cropped off, then set each `width` to 50% (lesson page) and 15% (README) of the new pixel width, rounded.
- When you add a lesson, add its row to the README **Lessons** table in the same form, and run `python scripts/agent_check.py README.md`.

## Tutorial diagrams

Concept figures inside a lesson follow [tutorial-diagrams.md](tutorial-diagrams.md). They are separate from the lesson screenshot: each figure has a light PNG and a dark PNG under `docs/images/`, and the lesson embeds them with `<picture>`. Replacing a concept diagram does not change the README Lessons table or the website thumbnail.

## WASM links and the website list

The browser builds are published on the personal site repo, local copy `C:\src\trailcode.github.io`, folder `quake-tech/`. The tutorials list is `quake-tech/index.html`, published at `https://trailcode.github.io/quake-tech/index.html`. Each lesson `NN` with folder `<folder>` has `quake-tech/tutNN_<folder>.html`, for example `quake-tech/tut04_bsp_node_compiler.html`. Lesson 00 has no WASM build.

Keep these in sync whenever a lesson, its screenshot, or its WASM build changes:

- Each lesson page `docs/tutorials/<lesson>.md` (01-13) has a blue button directly under its header screenshot: `[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tutNN_<folder>.html)`. The `width="234"` shows the 260 px button image at 90% of its pixel size. The button image is `docs/images/run-wasm-build.png`, shared by lessons 01-13. GitHub strips CSS, so keep it as this linked image rather than a styled HTML button. If the button art changes, replace that one file.
- The root `README.md` has the same blue button, also at `width="234"`, under the heading "Application (`quake-tech`)", linking to the main app at `https://trailcode.github.io/quake-tech/quake-tech.html`.
- The website list in `quake-tech/index.html` shows each lesson's screenshot as a small thumbnail, copied to `quake-tech/images/<lesson>.png` from `docs/images/<lesson>.png`. The thumbnail is displayed at 15% of its pixel width, the same size as the README Lessons table, and links to that lesson's WASM build.
- The thumbnail is a copy because the site is a separate repo. When you replace `docs/images/<lesson>.png`, copy it to `quake-tech/images/<lesson>.png` too, and update the thumbnail `width` if the pixel width changed.
- When you add, rename, or remove a lesson, update the README Lessons table, the lesson page (screenshot and WASM link), and the website list row (number, title, thumbnail, WASM link, tutorial link) together.

## Related

- Markdown tables: [markdown-tables.md](markdown-tables.md)
- Issue/PR drafts: [github-drafts.md](github-drafts.md)
