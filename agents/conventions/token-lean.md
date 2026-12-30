# Keeping agent context lean

Goal: give assistants **only what they need** for the task at hand. Full style guides stay in `docs/`; load them when editing those files.

## Default load (most tasks)

1. Root [agents.md](../../agents.md) — pointers only.
2. [ascii-source.md](ascii-source.md) — when touching `src/`, `tests/`, `tuts/`, or `quake-tech-lib/` C/C++ (not required for `src/doc/*.md`).
3. [docs/code_style.md](../../docs/code_style.md) — when writing C++ (do not duplicate in chat).
4. After creating or editing C++: `python scripts/format_cpp.py <touched paths>` then `python scripts/agent_check.py --style <touched paths>` ([cpp-format.md](cpp-format.md)). Markdown tables only: `agent_check.py --style`. Do not run `check-nonascii-src` / `align_md_tables --check` separately. Fix style findings on lines you wrote or touched.

**Do not** auto-load: `drafts/archive/`, full draft bodies, or large vendored trees under `third_party/`.

## Load on demand

| Task                           | Read                                                                                                   |
| ------------------------------ | ------------------------------------------------------------------------------------------------------ |
| User-visible UI / README       | [user-docs-sync.md](user-docs-sync.md) + target doc files only                                         |
| Editing Markdown tables        | [markdown-tables.md](markdown-tables.md)                                                               |
| Specific issue/PR              | One file under `drafts/issues/active/` or `drafts/prs/active/`                                         |
| User-facing Markdown style     | [docs/doc_style.md](../../docs/doc_style.md)                                                           |
| Architecture overview (`arch`) | [src/doc/architecture.md](../../src/doc/architecture.md) — then only the matching module page          |
| Open technical plan            | Matching file under [src/doc/plans/](../../src/doc/plans/) — then the module page for current behavior |
| One tutorial lesson            | The single `docs/tutorials/NN-*.md` (and its `agents/reproduce/NN-*.md` gate) — not the whole ladder   |
| Tutorial concept diagram       | [tutorial-diagrams.md](tutorial-diagrams.md) + the one lesson page that gets the figure                |
| Windows native CMake / MSBuild | [windows-build.md](windows-build.md) (VS 2026) + root [README.md](../../README.md)                     |
| Build / run instructions       | Root [README.md](../../README.md)                                                                      |

## Draft hygiene (saves tokens long-term)

- **Archive** merged drafts; keep `active/` small (open work only).
- Use **frontmatter** + short bodies in archive files (see [github-drafts.md](github-drafts.md)).
- Prefer **GitHub issue/PR links** over pasting long draft bodies into rules.
- Drop scratch files (`*-pr-body.txt`, duplicate templates).

## Developer docs in `src/doc/`

Module notes live under `src/doc/` (IDE folder `src\doc`; see root `CMakeLists.txt`). Filenames match module stems (`renderer.md` <-> `renderer.*` in the newest `tuts/NN_name/` folder). They are **not** user guides — do not duplicate root `README.md` controls/build text. Add a module page when the matching `src/` module lands; do not write pages for code that does not exist yet (use `src/doc/plans/` for intent).

| Module doc                                                                                               | When editing                                      |
| -------------------------------------------------------------------------------------------------------- | ------------------------------------------------- |
| [src/doc/architecture.md](../../src/doc/architecture.md)                                                 | Cross-cutting pipeline / module map (`arch`)      |
| [src/doc/view_collide.md](../../src/doc/view_collide.md)                                                 | `view/view_collide` (lib from 06)                 |
| [src/doc/view_aux.md](../../src/doc/view_aux.md)                                                         | Aux Earth view pane (`view_aux`)                  |
| [src/doc/main.md](../../src/doc/main.md)                                                                 | `tutNN.cpp` / `src/main.cpp` (viewer entry)       |
| [quake-tech-lib/include/hal/wgpu_app.h](../../quake-tech-lib/include/hal/wgpu_app.h)                     | HAL: GLFW/WebGPU/ImGui bootstrap                  |
| [quake-tech-lib/include/view/viewer_glue.h](../../quake-tech-lib/include/view/viewer_glue.h)             | Shared viewer glue (`tutNN.cpp` / `src/main.cpp`) |
| [quake-tech-lib/include/view/annotation_colors.h](../../quake-tech-lib/include/view/annotation_colors.h) | Shared overlay annotation colors                  |
| [src/doc/renderer.md](../../src/doc/renderer.md)                                                         | `renderer.*` (newest tutorial)                    |
| [src/doc/bsp_compile_node.md](../../src/doc/bsp_compile_node.md)                                         | `bsp_compile_node.*` (tutorial 04)                |
| [src/doc/query_leaf.md](../../src/doc/query_leaf.md)                                                     | `bsp/query_leaf` (runtime; lib from 07)           |
| [src/doc/bsp_query.md](../../src/doc/bsp_query.md)                                                       | `bsp/query` node oracle (lib from 06)             |
| [src/doc/bsp_layout_2d.md](../../src/doc/bsp_layout_2d.md)                                               | `ui/bsp_layout_2d` (lib from 05)                  |
| [src/doc/ui_bsp_tree.md](../../src/doc/ui_bsp_tree.md)                                                   | `ui/bsp_tree` (lib from 05)                       |
| [src/doc/bsp_leaf_tree.md](../../src/doc/bsp_leaf_tree.md)                                               | `bsp_leaf_tree.*` (tutorial 06)                   |
| [src/doc/bsp_compile_leaf.md](../../src/doc/bsp_compile_leaf.md)                                         | `bsp_compile_leaf.*` (tutorial 06)                |
| [src/doc/render_world.md](../../src/doc/render_world.md)                                                 | `render_world.*` (tutorials 06-07)                |
| [src/doc/portal_build.md](../../src/doc/portal_build.md)                                                 | `portal_build.*` (tutorials 07-08)                |
| [src/doc/pvs_calc.md](../../src/doc/pvs_calc.md)                                                         | `pvs_calc.*` (tutorials 09-10)                    |
| [src/doc/pvs_set.md](../../src/doc/pvs_set.md)                                                           | `pvs_set.*` (tutorial 07)                         |
| [src/doc/bsp_pick.md](../../src/doc/bsp_pick.md)                                                         | `bsp_pick.*` (tutorial 04)                        |
| [src/doc/render_overlay.md](../../src/doc/render_overlay.md)                                             | `<render/overlay.h>` (quake-tech-lib; lesson 04+) |
| [src/doc/pvs_encode_rle.md](../../src/doc/pvs_encode_rle.md)                                             | `pvs_encode_rle.*` (tutorial 06)                  |
| [src/doc/cull_frustum.md](../../src/doc/cull_frustum.md)                                                 | `cull_frustum.*` (tutorial 11)                    |
| [src/doc/world_io.md](../../src/doc/world_io.md)                                                         | `world_io.*` (tutorial 11)                        |
| [src/doc/world_validate.md](../../src/doc/world_validate.md)                                             | `world_validate.*` (tutorial 11)                  |

**On module changes:** read the matching `src/doc/<stem>.md` first. Update it in the same branch when you change public API, invariants, or developer usage patterns. Skip updates for internal-only refactors with no doc impact. Update [architecture.md](../../src/doc/architecture.md) when module boundaries or the compile/render pipeline change, and add the new module to the table above.

## Technical plans in `src/doc/plans/`

Open design and next-pass notes live under [src/doc/plans/](../../src/doc/plans/) (index: [README.md](../../src/doc/plans/README.md)). They are **not** the current-behavior module pages and **not** GitHub drafts (`agents/drafts/`).

Read the matching plan when continuing that topic. Update it in the same change when the approach or remaining work shifts. Keep `src/doc/<stem>.md` as what the code does now.

## Cursor / IDE rules

Keep personal rules minimal: point at `agents.md` and `agents/conventions/ascii-source.md`. Avoid copying whole style guides into global rules.

## What stays out of the repo

IDE configs (`.cursor/rules/`, etc.) — use repo `agents/` as the portable source of truth.
