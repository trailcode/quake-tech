# ASCII-only source text

Use this as a **Cursor rule** or paste into your assistant context when editing `src/` or `tests/`.

In `src/` and `tests/`, keep **comments and string literals 7-bit ASCII** (no Unicode punctuation or symbols: smart quotes, en/em dashes, arrows, ellipsis, etc.). Use ASCII equivalents (`-`, `...`, `->`, `sqrt(2)`, plain `'`).

Project style: [docs/code_style.md](../../docs/code_style.md) (sections **Formatting** / line endings and **Source encoding**).

## Verify

After editing `src/` or `tests/`, run (from repo root):

```powershell
.\scripts\check-nonascii-src.ps1
# or
.\scripts\check-nonascii-src.cmd
```

Exits `0` if clean, `1` if any codepoint above U+007F is found (prints `path:line:col` for each hit). Agents should run this before finishing source edits that touch comments or strings.
