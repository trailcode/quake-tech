# Agent / AI assistant notes

Repo-local hints for developers and AI assistants. Keep context small: see [conventions/token-lean.md](conventions/token-lean.md).

Root markers: [AGENTS.md](../AGENTS.md) / [agents.md](../agents.md).

## Quick index

| Need                     | File                                                                                                            |
| ------------------------ | --------------------------------------------------------------------------------------------------------------- |
| Agent rebuild (behavior) | [reproduce/](reproduce/) — phased construction playbook; start [reproduce/README.md](reproduce/README.md)       |
| Human rebuild tutorials  | [docs/tutorials/](../docs/tutorials/) — lessons parallel to reproduce                                       |
| Architecture overview    | [src/doc/architecture.md](../src/doc/architecture.md) — `arch`; per-module pages named after `src/` stems       |
| Module developer docs    | [src/doc/](../src/doc/) — read/update when editing matching `src/` files (see token-lean)                       |
| Technical plans          | [src/doc/plans/](../src/doc/plans/) — open design / next-pass notes (not `src/doc/<stem>.md`, not drafts)       |
| ASCII / `src/` edits     | [conventions/ascii-source.md](conventions/ascii-source.md) — `scripts/check-nonascii-src.ps1`                   |
| File naming              | [conventions/file-naming.md](conventions/file-naming.md) — broad scope then detail (`bsp_compile_leaf`)         |
| C++ style (full)         | [docs/code_style.md](../docs/code_style.md) — improbable `if` / usual `else`; skip/`continue` in `else`; bulk `format-src.ps1` discouraged |
| Windows native build     | [conventions/windows-build.md](conventions/windows-build.md) — VS 2026 / `Visual Studio 18 2026` / v145          |
| Docs when UI changes     | [conventions/user-docs-sync.md](conventions/user-docs-sync.md)                                                   |
| Issue/PR drafts          | [drafts/](drafts/) — [github-drafts.md](conventions/github-drafts.md)                                            |
| Token-saving rules       | [conventions/token-lean.md](conventions/token-lean.md)                                                           |
| Markdown tables          | [conventions/markdown-tables.md](conventions/markdown-tables.md)                                                 |

Full user-doc style: [docs/doc_style.md](../docs/doc_style.md).
