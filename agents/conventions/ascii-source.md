# ASCII-only source text

Use this as a **Cursor rule** or paste into your assistant context when editing `src/`, `tests/`, `tuts/`, or `quake-tech-lib/`.

In `src/`, `tests/`, `tuts/`, and `quake-tech-lib/`, keep **comments and string literals 7-bit ASCII** (no Unicode punctuation or symbols: smart quotes, en/em dashes, arrows, ellipsis, etc., and no UTF-8 BOM). Use ASCII equivalents (`-`, `...`, `->`, `sqrt(2)`, plain `'`).

Project style: [docs/code_style.md](../../docs/code_style.md) (sections **Formatting** / line endings and **Source encoding**).

## Verify

After editing or creating C++ under those trees, run from repo root:

```powershell
python scripts/format_cpp.py <touched paths>
python scripts/agent_check.py --style <touched paths>
```

See [cpp-format.md](cpp-format.md) for formatting the whole tree.

`agent_check.py` checks ASCII for C/C++ and, for `.md` paths, Markdown table alignment (`--check`). With no paths it scans `src/`, `tests/`, `tuts/`, and `quake-tech-lib/`. Exits `0` if clean, `1` otherwise (prints `path:line:col` for each ASCII hit). Do not run the individual scripts unless that one failed.

Standalone ASCII only: `.\scripts\check-nonascii-src.ps1` (or `.cmd`).

Style check (vertical rhythm, if-initializer, sorted `<>` includes): required after C++ edits via `python scripts/agent_check.py --style <paths>` (or `python scripts/code_style_check.py [paths]`). Fix findings on lines you wrote or touched; lambda bodies are checked too. `python scripts/code_style_check.py --fix <paths>` auto-fixes blank lines and simple if-initializer folds.
