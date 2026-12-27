# clang-format (C/C++)

Use when you create or edit C/C++ under `src/`, `tests/`, `tuts/`, or `quake-tech-lib/`.

Style rules live in the repo-root [`.clang-format`](../../.clang-format) and [docs/code_style.md](../../docs/code_style.md). clang-format applies layout; `agent_check.py --style` still checks vertical rhythm, if-initializers, and sorted `<>` includes.

## Script

From the repo root:

```powershell
python scripts/format_cpp.py
```

With no arguments, formats every `*.cpp`, `*.h`, `*.hpp`, and `*.inl` under `src/`, `tests/`, `tuts/`, and `quake-tech-lib/`.

Format only files you touched:

```powershell
python scripts/format_cpp.py src/main.cpp quake-tech-lib/src/mesh.cpp
```

Requires `clang-format` on PATH, or the default LLVM install on Windows (`C:\Program Files\LLVM\bin\clang-format.exe`).

Windows shortcut (same behavior):

```powershell
.\scripts\format-src.cmd
.\scripts\format-src.ps1
```

## Agent workflow

After C++ edits:

1. `python scripts/format_cpp.py <touched paths>`
2. `python scripts/agent_check.py --style <touched paths>` (and fix findings on lines you touched)

Formatting the whole repo is fine for a deliberate style pass; on day-to-day tasks prefer the path list so the diff stays small.

Respect `// clang-format off` / `// clang-format on` around hand-aligned tables and similar regions (see **Tabular layout** in `docs/code_style.md`).