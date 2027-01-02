# Documentation style

Use this guide when editing **user-facing Markdown**: the root `README.md`, `docs/` (tutorials and the two style guides), and (if present) `CHANGELOG.md`. Developer module notes live under **`src/doc/`**; agent rebuild playbooks under **`agents/reproduce/`**. For C++ in `src/` / `tests/` / `tuts/`, see **[code_style.md](code_style.md)**.

## Canonical files (edit these)

| File                  | Purpose                                                                                       |
| --------------------- | --------------------------------------------------------------------------------------------- |
| `README.md` (root)    | Project overview, build/run, scaffold                                                         |
| `docs/tutorials/`     | Human guided-rebuild lessons (stubs -> full); see [README.md](tutorials/README.md)            |
| `docs/code_style.md`  | C++ style (in `src/` / `tests/` / `tuts/`)                                                    |
| `docs/doc_style.md`   | This file - Markdown / user docs style                                                        |
| `src/doc/`            | Developer module notes (stems match `src/`; overview `architecture.md` / **arch**)            |
| `src/doc/plans/`      | Open technical plans (intent / gaps / next pass); not module reference                        |
| `agents/README.md`    | Agent / contributor index                                                                     |
| `agents/reproduce/`   | Agent phased rebuild playbook (behavior match); not day-to-day edits                          |
| `scripts/`            | Helper scripts: `agent_check.py`, `code_style_check.py`, `align_md_tables.py`, ASCII / format |
| `CHANGELOG.md` (root) | Release notes ([Keep a Changelog](https://keepachangelog.com/)) when present                  |

## Writing conventions

- **Audience**: Developers working on this project and learners following the tutorials; prefer plain language and short steps.
- **Tutorial "You will build" / "Concepts"**: a named module, API, or term ends with a colon; each point is its own nested bullet. Same shape in `agents/reproduce/` Prompt **Goal** lists. See [_lesson-template.md](tutorials/_lesson-template.md).
- **Headings**: Use `##` / `###` for sections; keep the README table of contents useful when adding major sections.
- **Keyboard shortcuts**: Prefer `<kbd>Ctrl</kbd>+<kbd>C</kbd>` style when documenting shortcuts.
- **Tables**: Use **aligned** GFM pipe tables (pad columns so `|` lines up in the source). They render on GitHub preview and stay readable in the editor. Preferred form and helper script: [agents/conventions/markdown-tables.md](../agents/conventions/markdown-tables.md).
- **Cross-links**: Prefer relative links (`docs/code_style.md`, `#anchor`) that work on GitHub. Prefer anchors that match heading text.
- **Line endings**: LF, as in **Line endings** in [code_style.md](code_style.md).
- **Encoding**: The **ASCII-only** rule in `code_style.md` applies to C++ in `src/`, `tests/`, and `tuts/`, not to these guides; Unicode in user docs is acceptable when it helps clarity.
- **Code fences**: Give every fenced block a language so GitHub colors the source. Use `cpp` for C++ and camera formulas, `powershell` for shell commands, and `text` for file lists and frame-loop outlines.

## Images

| Kind              | Path                                                 | Syntax                                                  |
| ----------------- | ---------------------------------------------------- | ------------------------------------------------------- |
| Screenshots       | `images/name.png`                                    | `![alt](images/name.png)`                               |
| Tutorial diagrams | `images/NN-topic.png` and `images/NN-topic-dark.png` | `<picture>` with the light file as the fallback `<img>` |

Rules:

- Use **Markdown image syntax only**. Avoid raw HTML `<img src="...">` unless there is a strong reason; relative paths in raw HTML do not follow the same rewriting rules.
- Commit new screenshots under `docs/images/` (create the folder when the first one is added).
- Sizing is a strong reason for HTML: lesson header screenshots use `<img src="../images/<lesson>.png" alt="..." width="W">` at 50% of the pixel width, and the root README Lessons table uses the same files at 15%. See [agents/conventions/user-docs-sync.md](../agents/conventions/user-docs-sync.md#lesson-screenshots).
- Tutorial concept diagrams follow [agents/conventions/tutorial-diagrams.md](../agents/conventions/tutorial-diagrams.md): one look, a light file and a dark file, and a `<picture>` embed at half the pixel width. Theme pairs are a strong reason for that HTML.

## Checks after editing

After creating or editing Markdown tables, run the check-only report from the repo root:

```powershell
python scripts/agent_check.py docs/doc_style.md README.md
```

`agent_check.py` verifies table alignment for `.md` paths (and 7-bit ASCII for C/C++). Use `python scripts/align_md_tables.py <paths>` (no `--check`) to write aligned tables.

## When behavior changes

Follow [agents/conventions/user-docs-sync.md](../agents/conventions/user-docs-sync.md) in the same branch/PR as the code.

## Related docs

- **[code_style.md](code_style.md)** - C++ style (formatting, vertical rhythm, fail fast, ASCII source).
- **[src/doc/architecture.md](../src/doc/architecture.md)** - Developer overview (`arch`); sibling pages named after `src/` stems.
- **[tuts/README.md](tuts/README.md)** - Human rebuild lessons (parallel to `agents/reproduce/`).
- **[../agents/conventions/user-docs-sync.md](../agents/conventions/user-docs-sync.md)** - Checklist for which docs to update when features change.
