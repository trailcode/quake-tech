# Documentation style

Use this guide when editing **user-facing Markdown** in `docs/`, the root `README.md`, and (if present) `CHANGELOG.md`. Developer module notes live under **`src/doc/`** (not this style guide's primary audience). For C++ in `src/` / `tests/`, see **[code_style.md](code_style.md)**.

## Canonical files (edit these)

| File                   | Purpose                                                                                |
| ---------------------- | -------------------------------------------------------------------------------------- |
| `README.md` (root)     | Project overview, build/run, scaffold                                                  |
| `src/doc/`             | Developer module notes (stems match `src/`; overview `architecture.md` / **arch**)     |
| `src/doc/plans/`       | Open technical plans (intent / gaps / next pass); not module reference                 |
| `docs/tutorials/`      | Human guided-rebuild lessons (stubs -> full); see [tutorials/README.md](tutorials/README.md) |
| `docs/code_style.md`   | C++ style (in `src/` / `tests/`)                                                       |
| `docs/doc_style.md`    | This file — Markdown / user docs style                                                 |
| `agents/README.md`     | Agent / contributor index                                                              |
| `agents/reproduce/`    | Agent phased rebuild playbook (behavior match); not day-to-day edits                   |
| `CHANGELOG.md` (root)  | Release notes ([Keep a Changelog](https://keepachangelog.com/)) when present           |

## Writing conventions

- **Audience**: Developers working on this project and learners following the tutorials; prefer plain language and short steps.
- **Headings**: Use `##` / `###` for sections; keep the README table of contents useful when adding major sections.
- **Keyboard shortcuts**: Prefer `<kbd>Ctrl</kbd>+<kbd>C</kbd>` style when documenting shortcuts.
- **Tables**: Use **aligned** GFM pipe tables (pad columns so `|` lines up in the source). Preferred form: [agents/conventions/markdown-tables.md](../agents/conventions/markdown-tables.md).
- **Cross-links**: Prefer relative links (`docs/code_style.md`, `#anchor`) that work on GitHub.
- **Encoding**: The **ASCII-only** rule in `code_style.md` applies to `src/` and `tests/`, not to these guides; Unicode in user docs is acceptable when it helps clarity.

## Images

- Use **Markdown image syntax** (`![alt](path)`). Prefer committing screenshots under `docs/images/` if added later.
- Avoid raw HTML `<img>` unless there is a strong reason.

## When behavior changes

Follow [agents/conventions/user-docs-sync.md](../agents/conventions/user-docs-sync.md) in the same branch/PR as the code.

## Related

- **[src/doc/architecture.md](../src/doc/architecture.md)** — Developer overview (`arch`); sibling pages named after `src/` stems.
- **[tutorials/README.md](tutorials/README.md)** — Human rebuild lessons (parallel to `agents/reproduce/`).
- **[code_style.md](code_style.md)** — C++ style.
- **[../agents/conventions/user-docs-sync.md](../agents/conventions/user-docs-sync.md)** — Checklist for which docs to update when features change.
