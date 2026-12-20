# Coding style

Use this style when editing or adding C/C++ code in this project (files under `src/` and `tests/`, not `third_party/` or build output).

## Headers

- Use **`#pragma once`** for include guards (no `#ifndef`/`#define`/`#endif`).
- **Include order**: Put the **closest / most direct** dependencies first.
  - In a **`.cpp`** file: include **this file's own header first** (e.g. in `renderer.cpp`, the first line is `#include "renderer.h"`). Then other project headers it needs, then external/system headers (`<...>`). Use a blank line before the `<...>` block when you have both.
  - In a **`.h`** file: include the project headers this file directly depends on first. Then external/system headers. So **project (`"..."`) before external (`<...>`)**, with the most relevant project header at the very top when there is one.
- Prefer **forward declarations** for types used only as pointers/references when it reduces includes.

## Naming

- **Classes / structs**: PascalCase with underscores, e.g. `Renderer`, `Wgpu_context`, `App_frame`.
- **Enums**: PascalCase; enum values either PascalCase or descriptive with underscores (e.g. `Full`, `_count` for sentinel).
- **Member variables**: `m_` prefix (e.g. `m_device`, `m_pipeline`). Static members: `s_` prefix.
- Prefer clear domain prefixes for related member groups (e.g. `m_surface_*`) instead of mixed short forms.
- **Source file stems** under `src/` / `tests/`: broad kind then detail (`decoder_imagery`, not `imagery_decoder`). See [agents/conventions/file-naming.md](../agents/conventions/file-naming.md).
- **Constants** (e.g. lookup arrays for enums): `c_` prefix.
- **Functions / methods**: snake_case (e.g. `create_pipeline`, `resize_surface`).
- **Private methods** and **file-local helpers** (anonymous-namespace free functions in a `.cpp`): snake_case with trailing underscore (e.g. `request_adapter_`, `wait_future_`).
- **Type aliases**: snake_case with suffix by role when helpful (e.g. `*_ptr`, `*_rslt`). Typedefs like `ScreenCoords` may be PascalCase.
- **Macros**: UPPER_SNAKE_CASE.

## Formatting

### Line endings

- Use **LF** (`\n`) for all project-owned text files: `src/`, `tests/`, `scripts/`, `cmake/`, `docs/`, `agents/`, and other project paths listed in **`.gitattributes`**.
- Do **not** mix CRLF and LF in the same file; mixed endings trigger editor warnings and noisy diffs.
- **`third_party/`** is vendored upstream code and is not normalized by this rule.
- On Windows, configure your editor to **LF** for C++. Prefer `git config core.autocrlf false` in this repo so Git does not reintroduce CRLF on checkout. Git applies the rules in `.gitattributes` on commit.

### clang-format

Root **`.clang-format`** is the style source of truth. Anything not listed inherits **`BasedOnStyle: LLVM`**.

**Bulk format (discouraged for multi-person or mature projects):**

```powershell
.\scripts\format-src.ps1
# or
.\scripts\format-src.cmd
```

That rewrites every `*.cpp` / `*.h` / `*.hpp` / `*.inl` under `src/` and `tests/`. Use it only early (solo / young project) or on an agreed cleanup branch. On a shared or mature tree, prefer formatting **only files you touch** (`clang-format -i path`) or matching the surrounding file by hand — mass runs create noisy diffs and merge pain. See the header comment in `scripts/format-src.ps1`.

Settings (must stay in sync with `.clang-format`):

- **`BasedOnStyle: LLVM`**
- **`IndentWidth: 2`** / **`TabWidth: 2`** — 2 spaces; no tabs
- **`ColumnLimit: 128`**
- **`BreakBeforeBraces: Allman`** — opening `{` on the next line
- **`BreakConstructorInitializers: BeforeComma`**
- **`AccessModifierOffset: -1`**
- **`PointerAlignment: Left`** — `int* p`, `const Renderer& r`
- **`AlignConsecutiveDeclarations: true`**
- **`AlignConsecutiveAssignments: true`**
- **`AllowShortIfStatementsOnASingleLine: false`**
- **`AllowShortLambdasOnASingleLine: Inline`**
- **`IndentCaseLabels: false`**
- **`SortIncludes: false`** — follow **Headers** above manually

Use **`// clang-format off`** / **`// clang-format on`** only around regions where layout must be preserved. Prefer formatting the file normally; do **not** wrap an entire translation unit.

### Tabular layout (clang-format off)

When a block is naturally a **table** (parallel keys/values, assignments, or short `switch` cases), align columns by hand and wrap **only that block**:

```cpp
// clang-format off
out.clear_r = b("clear_r", defaults.clear_r);
out.clear_g = b("clear_g", defaults.clear_g);
out.clear_b = b("clear_b", defaults.clear_b);
// clang-format on
```

- Keep `off`/`on` tight to the table; leave surrounding code under normal clang-format.

### Vertical rhythm (blank lines)

Not enforced by clang-format. Treat each **logical beat** as its own short paragraph:

- Put a **blank line between consecutive `if` statements** that have no `else`.
- After a **local lambda or helper** closes (`};`), put a blank line before the first use or following statement.
- Inside a short helper, separate **setup**, **early return**, and **main body** with blank lines when each is a distinct step.
- Before a final **`return`**, put a blank line when the function already performed a side effect above.
- Between sequential but distinct ImGui actions, prefer a blank line so the chain does not read as one run-on block.

Do not sprinkle blank lines inside a tight expression or a one-line `if` body; the goal is readable beats, not sparse files.

### Control flow polarity

**More improbable events first — no other way.** When one branch is rare/special and the other is usual, test the uncommon case in the `if`; put the usual path in the `else` (or after the `if`). Do not invert this for "happy-path first," early-return style, or personal taste.

```cpp
// Common case is a clean split (no straddlers). Improbable case in if; usual path in else.
if (!straddlers.empty())
{
  for (const Convex_polygon& poly : straddlers)
    split_polygon_(poly, plane, front_list, back_list);
}
else
  place_polygons_(polygons, front_list, back_list);
```

Wrong: `if (straddlers.empty()) { ... } else { /* split every straddler */ }`.

Same rule for success/failure:

```cpp
if (!error.empty())
  show_message("Failed...");
else
{
  // apply / succeed
}
```

Wrong: success work in the `if` and failure in the `else`.

**Skip vs work (`continue`):** when one branch only skips and the other does the work, put the work in the `if` and the skip in the `else`. Prefer a "do the work" test (`!covered`) over skip-first. This wins over "improbable `if`" for that pair.

```cpp
if (!covered)
{
  keep.insert(cand);
  descendants.push_back(cand);
}
else
  continue;
```

Wrong:

```cpp
if (covered)
  continue;
else
{
  keep.insert(cand);
  descendants.push_back(cand);
}
```

### Other conventions (not enforced by clang-format)

- Brace-initialize members (`bool ok {false};`).
- Declare locals close to first use.
- Omit braces on single-statement `if`/`for`/`while` bodies when clear.

## Documentation

User-facing Markdown is covered in **[doc_style.md](doc_style.md)**. This file is for **`src/` / `tests/` C++ only**.

## Code organization

- **Reader-first order** (`.cpp`): Put **public API and high-level workflow** at the top of the file (constructors, main entry points, orchestration). Put **lower-level details** below so the first screen shows what the module does before how it does it.
- **Helper functions** (`.cpp`): Prefer **file-local helpers** in an anonymous namespace at the **bottom** of the implementing `.cpp` file (trailing `_` name; see **Naming**). Forward-declare them near the top (or above their first use) when needed. Avoid large helper blocks at the top of the file.
- **PIMPL** (`class Foo; class Foo::Impl`): Use when hiding implementation details or when you want to swap implementations. Keep the public surface in the header; put data members and private logic in `Impl` inside the `.cpp`.
- **Templates**: Prefer putting template implementations in `.inl` files included from the header when they grow large.

## Don't Repeat Yourself (DRY)

- DRY is important, but it is guidance, not a strict rule.
- Prefer a self-contained workflow you can read top-to-bottom over distant abstractions whose only win is deleting a few repeated lines.
- Avoid hasty abstractions: do not generalize too early before patterns are stable.
- Prefer readability over clever reuse when repetition is small and explicit code is clearer.
- **Rule of thumb**: extract when the behavior is **the same and stable**; wait when the pattern is still moving. If you extract, prefer a **file-local helper at the bottom of the `.cpp`**.

## Fail fast

Use **fail fast**: detect problems as early as possible. Do not hide programmer mistakes with silent fallbacks unless that behavior is an explicit, documented product decision.

Separate **who is responsible** for the fault:

### Programmer errors (use asserts)

Use asserts for conditions that must hold if the code and call patterns are correct:

- Preconditions that callers are required to satisfy.
- Internal invariants, impossible `else` branches after exhaustive handling.
- "This should never happen" after a switch or state machine where all cases were meant to be covered.

These are **not** expected at runtime in correct usage; they signal a bug to fix. Do not use asserts for user input, files, or the operating system.

### User mistakes and external failures (return errors or status)

Use explicit error paths (`std::string& error`, `bool` returns, status types) for faults that can happen in **valid** programs:

- Missing GPU adapter/device, surface configure failure, shader compile errors.
- File missing, disk full, permission denied — return or propagate failure; surface a message. **Never** assert on these.

| Kind of problem                                   | Mechanism                                      |
| ------------------------------------------------- | ---------------------------------------------- |
| Bug, contract violation, impossible branch        | Assert                                         |
| User error, I/O, OS, recoverable external failure | Explicit error return / status                 |

## Comments

- Use `//` for line comments.
- Document non-obvious parameters or lifetime requirements (e.g. `// \`device\` must outlive this object`).
- Prefer brief inline comments for non-obvious logic; keep comments in sync with code.

## Source encoding (ASCII only)

- **Comments, string literals, and documentation** in `src/` and `tests/` must be **7-bit ASCII** only (code points U+0000 through U+007F). Do not use Unicode punctuation or symbols (e.g. en dash, em dash, ellipsis, arrows) or curly/smart apostrophes.
- Use ASCII substitutes instead, for example:
  - Ranges: `0-255`, `1-9` (hyphen), not en dash.
  - Punctuation in prose: `-` for dash; `...` for ellipsis; `->` for "maps to" / arrows in comments; plain `'` for apostrophes.
  - Math in comments: spell out (`sqrt(2)`, `theta`) or use ASCII operators.
- For AI tools: the same rule is summarized in `agents/conventions/ascii-source.md`. Verify with `.\scripts\check-nonascii-src.ps1` (or `.cmd`); exits non-zero on any hit.

## C++ usage

- Prefer **`enum class`** for enumerations.
- Use **`std::optional`** where a value may be absent.
- Use **`const`** and **`const&`** for parameters and accessors where appropriate.
- Prefer **glm vector types** (`glm::vec2/vec3/vec4`, `glm::dvec*`) for geometric/color-like grouped values instead of raw C arrays when storing or passing data in project code. Use raw arrays only at API boundaries that require `float*`/`double*` (e.g. some ImGui or WebGPU calls), and convert at the boundary.
- Keep consistent with existing file style (e.g. include order, brace placement) when editing.
