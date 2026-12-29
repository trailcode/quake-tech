# Coding style

Use this style when editing or adding C/C++ code in this project (files under `src/`, `tests/`, `tuts/`, and `quake-tech-lib/`, not `third_party/` or build output).

## Headers

- Use **`#pragma once`** for include guards (no `#ifndef`/`#define`/`#endif`).
- **Include order**: Put the **closest / most direct** dependencies first.
  - In a **`.cpp`** file: include **this file's own header first** (e.g. in `renderer.cpp`, the first line is `#include "renderer.h"`). Then other project headers it needs, then external/system headers (`<...>`). Use a blank line before the `<...>` block when you have both.
  - In a **`.h`** file: include the project headers this file directly depends on first. Then external/system headers. So **project (`"..."`) before external (`<...>`)**, with the most relevant project header at the very top when there is one.
  - **quake-tech-lib** headers use angle includes: `#include <geom/polygon.h>`, `#include <hal/wgpu_app.h>`, `#include <render/camera.h>`, `#include <ui/nav_cursor.h>`, and the other headers under `quake-tech-lib/include`. Treat those as project headers (with the quoted project includes), not as third-party headers. In a tutorial that uses the library, and inside the library itself, add a trailing comment naming the lesson that introduced that header: `#include <geom/polygon.h> // lesson 02`.
  - **HAL** (`quake-tech-lib/include/hal/`): Hardware Abstraction Layer for the host. GLFW window, WebGPU device and surface, Dear ImGui bootstrap, and the frame swapchain live here. Include `#include <hal/wgpu_app.h>` and call `qt::hal`. BSP, render, and UI headers stay in their own folders.
  - **`tutNN.cpp`**: group includes as in [agents/conventions/tutorial-sources.md](../agents/conventions/tutorial-sources.md) (`tut06.cpp` is the reference). Borrowed library headers and viewer glue form one contiguous `<>` block, sorted alphabetically by path, then this snapshot's quoted locals and ImGui.
  - **`<>` includes are sorted**: in each consecutive block of `#include <path>` lines, order the paths alphabetically (ASCII). A blank line, a quoted `#include "..."`, or any other line ends the block. Keep a trailing `// lesson NN` comment on the same line as its include.
- Prefer **forward declarations** for types used only as pointers/references when it reduces includes.

## Naming

- **Classes / structs**: PascalCase with underscores, e.g. `Renderer`, `Wgpu_context`, `App_frame`.
- **Enums**: PascalCase; enum values either PascalCase or descriptive with underscores (e.g. `Full`, `_count` for sentinel).
- **Member variables**: `m_` prefix (e.g. `m_device`, `m_pipeline`). Static members: `s_` prefix.
- Prefer clear domain prefixes for related member groups (e.g. `m_surface_*`) instead of mixed short forms.
- **Source file stems** under `src/` / `tests/` / `tuts/`: broad kind then detail (`decoder_imagery`, not `imagery_decoder`). See [agents/conventions/file-naming.md](../agents/conventions/file-naming.md).
- **Constants** (e.g. lookup arrays for enums): `c_` prefix.
- **Functions / methods**: snake_case (e.g. `create_pipeline`, `resize_surface`).
- **Private methods** and **file-local helpers** (anonymous-namespace free functions in a `.cpp`): snake_case with trailing underscore (e.g. `request_adapter_`, `wait_future_`).
- **Type aliases**: snake_case with suffix by role when helpful (e.g. `*_ptr`, `*_rslt`). Typedefs like `ScreenCoords` may be PascalCase.
- **Macros**: UPPER_SNAKE_CASE.

## Formatting

### Line endings

- Use **LF** (`\n`) for all project-owned text files: `src/`, `tests/`, `tuts/`, `scripts/`, `cmake/`, `docs/`, `agents/`, and other project paths listed in **`.gitattributes`**.
- Do **not** mix CRLF and LF in the same file; mixed endings trigger editor warnings and noisy diffs.
- **`third_party/`** is vendored upstream code and is not normalized by this rule.
- On Windows, configure your editor to **LF** for C++ (Visual Studio: *File > Advanced Save Options*, or normalize when prompted). In this repo, run `git config core.autocrlf false` so Git does not reintroduce CRLF on checkout. Git applies the rules in `.gitattributes` on commit.

### clang-format

Root **`.clang-format`** is the style source of truth; the settings below match that file. Anything not listed inherits **`BasedOnStyle: LLVM`** (e.g. spaces not tabs, short loops not collapsed to one line).

**Bulk format (discouraged for multi-person or mature projects):**

```powershell
python scripts/format_cpp.py
# or
.\scripts\format-src.ps1
.\scripts\format-src.cmd
```

With no arguments, that rewrites every `*.cpp` / `*.h` / `*.hpp` / `*.inl` under `src/`, `tests/`, `tuts/`, and `quake-tech-lib/`. Pass paths to format only what you changed:

```powershell
python scripts/format_cpp.py src/main.cpp quake-tech-lib/include/geom/mesh.h
```

Agents use `format_cpp.py` on touched paths before `agent_check.py --style` ([agents/conventions/cpp-format.md](../agents/conventions/cpp-format.md)). Reserve a full-tree run for an agreed cleanup branch; mass formatting creates noisy diffs on active branches.

Settings:

- **`BasedOnStyle: LLVM`** - Start from the LLVM preset; only the options below override it.
- **`IndentWidth: 2`** / **`TabWidth: 2`** - Indent with **2 spaces**; do not use tab characters.
- **`ColumnLimit: 128`** - Prefer wrapping before column 128.
- **`BreakBeforeBraces: Allman`** - Opening `{` on the **next line** for classes, structs, functions, control statements, namespaces, and enums.
- **`BreakConstructorInitializers: BeforeComma`** - Constructor initializer lists break **before** each comma (comma starts the continuation line).
- **`AccessModifierOffset`** - Inherited from LLVM (`-2`). Access specifiers sit two columns left of the member indent: `public:`, `private:`, `protected:` at column 0 for a class at indent 0.
- **`PointerAlignment: Left`** - Attach `*` / `&` to the type: `int* p`, `const Renderer& r`.
- **`AlignConsecutiveDeclarations: true`** - Align types and names across consecutive declarations in the same block when it helps readability.
- **`AlignConsecutiveAssignments: true`** - Align `=` across consecutive assignments in the same block when it helps readability.
- **`AllowShortIfStatementsOnASingleLine: false`** - Do not put an entire `if` (condition + body) on one line; condition and statement stay on separate lines. You may still omit braces for a single-statement body.
- **`AllowShortLambdasOnASingleLine: Inline`** - Very short **inline** lambdas may stay on one line; longer lambdas break across lines.
- **`IndentCaseLabels: false`** - `case` / `default` labels align with the surrounding `switch`, not extra-indented under it.
- **`SortIncludes: false`** - clang-format leaves `#include` lines in place. Follow **Headers** above (own header first in `.cpp`, project includes before external ones, and sorted `<>` blocks).

Use **`// clang-format off`** / **`// clang-format on`** only around regions where layout must be preserved. Prefer formatting the file normally; do **not** wrap an entire translation unit.

### Tabular layout (clang-format off)

When a block is naturally a **table** (parallel keys/values, assignments, call arguments, or short `switch` cases), align columns by hand and wrap **only that block**:

```cpp
// clang-format off
out.clear_r  = b("clear_r",  defaults.clear_r);
out.show_aux = b("show_aux", defaults.show_aux);
out.pan_aux  = b("pan_aux",  defaults.pan_aux);
// clang-format on
```

```cpp
// clang-format off
return nlohmann::json{
    {"room_min", s.room_min},
    {"room_max", s.room_max},
    {"hall_len", s.hall_len},
};
// clang-format on
```

```cpp
// clang-format off
switch (side)
{
case Side::Front:    ++result.front_count;    break;
case Side::Back:     ++result.back_count;     break;
case Side::On:       ++result.on_count;       break;
case Side::Straddle: ++result.straddle_count; break;
default:             ++result.other_count;    break;
}
// clang-format on
```

- Put the comma **immediately after** the key (`{"key",  value}`), then pad spaces so the value column lines up.
- Use one entry per line for object/map-like initializers when aligning.
- For a **`switch` of short, parallel cases**, put each `case`/`default` on **one line** and align the label, statement(s), and trailing `break;` into columns. Keep `IndentCaseLabels: false` (labels align with `switch`), and prefer this only when every case is a simple one-liner. An arm whose body spans more than one line takes a blank line before the next arm (see **Vertical rhythm**).
- Keep `off`/`on` tight to the table; leave surrounding code under normal clang-format.

`AlignConsecutiveDeclarations` / `AlignConsecutiveAssignments` already help many declaration and assignment runs; use explicit `off`/`on` when clang-format would still break a hand-aligned key/value or argument table.

### Vertical rhythm (blank lines)

Not enforced by clang-format. Treat each **logical beat** as its own short paragraph:

- Put a **blank line between consecutive `if` statements** that have no `else` (each is its own block).
- After an `if` with no `else` whose then-body **exits** (`return` / `continue` / `break`), put a blank line before the next statement in the same block (the success path).
- After a **`switch` arm whose body spans more than one line**, put a blank line before the next `case` or `default`. Keep a one-line body adjacent to the next arm, including a column-aligned table and fall-through labels whose statement sits on the last label's line (`case A:` / `case B: foo(); break;`). A single statement on the line after its label (`case Kind::A:` / `return x;`) is still a one-line body.
- After a **local lambda or helper** closes (`};`), put a blank line before the first use or following statement.
- Inside a short helper, separate **setup**, **early return**, and **main body** with blank lines when each is a distinct step.
- After a multi-statement `if { ... }` (or single-statement `if` that mutates state), put a blank line before trailing same-row UI such as `ImGui::SameLine`.
- After a **lookup table / constexpr array**, put a blank line before the locals or code that use it.
- Before a final **`return`**, put a blank line when the function already performed a side effect (e.g. save) above.
- Between sequential but distinct ImGui actions (e.g. `TextWrapped` / `TextDisabled`, then `Spacing`; or one `Button` then `SameLine` / next `Button`), prefer a blank line so the chain does not read as one run-on block.

Separate a multi-line arm from the next arm:

```cpp
// clang-format off
switch (action)
{
case Action::Rebuild:
  if (std::string error; !world.rebuild(error))
    show_message(error);
  break;

case Action::Reset:      world.reset();  break;
case Action::Toggle_aux: m_aux = !m_aux; break;
}
// clang-format on
```

Do not sprinkle blank lines inside a tight expression, a one-line `if` body, or a run of one-line `case` bodies; the goal is readable beats, not sparse files.

Local check: `python scripts/code_style_check.py` (scans `src/`, `tests/`, `tuts/`, `quake-tech-lib/`, lambda bodies included). `--fix` inserts missing blank lines and folds simple decl-then-if loop bodies; re-run without it to see what needs a manual edit. Sorted `<>` includes are reported by the `angle-include-sort` rule. After C++ edits, run `python scripts/format_cpp.py <touched paths>` then `python scripts/agent_check.py --style <touched paths>` (ASCII plus style) and fix findings on lines you wrote or touched.

### Control flow polarity

When both branches are short and one is the normal success path, prefer **happy-path first**:

```cpp
if (!content.empty())
{
  // apply / succeed
}
else
  show_message("Failed...");
```

rather than leading with the failure `if` and putting the main work in `else`, unless an early-return failure keeps the success path flatter.

**Skip vs work (`continue`):** when a loop iteration is skipped under some condition, skip first with an early `continue` and keep the work flat after it (blank line between them; see **Vertical rhythm**). Do not wrap the work in an `if` just to hang `else continue;` on it.

```cpp
for (const Candidate& cand : candidates)
{
  if (is_covered_(cand, keep))
    continue;

  keep.insert(cand);
  descendants.push_back(cand);
}
```

Wrong:

```cpp
for (const Candidate& cand : candidates)
{
  if (!is_covered_(cand, keep))
  {
    keep.insert(cand);
    descendants.push_back(cand);
  }
  else
    continue;
}
```

An `else continue;` as the last statement of a loop body is redundant; omit it.

### Other conventions (not enforced by clang-format)

- Brace-initialize members (`bool ok {false};`).
- Declare locals close to first use.
- Omit braces on single-statement `if`/`for`/`while` bodies when clear.
- When a `for` or `while` body is only a declaration and an `if` that tests that name, fold it into an if-with-initializer and drop the loop braces:

```cpp
for (Convex_poly& poly : polygons)
  if (Leaf_info* leaf = find_leaf_(poly.leaf_id); leaf != nullptr)
  {
    leaf->area += poly.area();
    leaf->count += 1;
  }
```

Keep the loop braces when the loop is the unbraced then-branch of an `if` that has an `else`: dropping them would bind `else` to the inner `if`.

Optional local check: `python scripts/code_style_check.py --rule if-initializer`.

## Documentation

User-facing Markdown (`README.md`, `docs/`, tutorials, `src/doc/`, plus the style guides) is covered in **[doc_style.md](doc_style.md)**. This file is for **`src/` / `tests/` / `tuts/` C++ only**.

## Code organization

- **Reader-first order** (`.cpp`): Put **public API and high-level workflow** at the top of the file (constructors, main entry points, orchestration). Put **lower-level details** below so the first screen shows what the module does before how it does it.
- **Helper functions** (`.cpp`): Prefer **file-local helpers** in an anonymous namespace at the **bottom** of the implementing `.cpp` file (trailing `_` name; see **Naming**). Forward-declare them near the top (or above their first use) when needed. Avoid large helper blocks at the top of the file.
- **PIMPL** (`class Foo; class Foo::Impl`): Use when hiding implementation details or when you want to swap implementations. Keep the public surface in the header; put data members and private logic in `Impl` inside the `.cpp`.
- **Templates**: Keep the **public header** (`.h`) for types, constants, and template **declarations** only. Put template **definitions** in a sibling **`stem.inl`** next to the header (same directory, same stem), included **once** at the **bottom** of the `.h` after the closing `namespace` brace:

  ```cpp
  // my_module.h
  namespace view {
  template <typename T>
  void foo(T& x);
  } // namespace view

  #include "my_module.inl"
  ```

  ```cpp
  // my_module.inl  (first line: comment that it is included only from my_module.h)
  namespace view {
  template <typename T>
  void foo(T& x) { ... }
  } // namespace view
  ```

  Reference: `quake-tech-lib/include/ui/earth_nav.h` and `earth_nav.inl`. Use this when bodies are non-trivial or pull in extra headers (ImGui, GLFW); tiny one-liners may stay in the `.h`. Do not compile `.inl` on its own or `#include` it from `.cpp` files.

- **Shared API origin (`quake-tech-lib` and tutorial glue):** Library headers use a trailing include comment for the lesson that introduced the module: `#include <world/test.h> // lesson 02`. In tutorial `tutNN.cpp`, tag **main-scope** calls to borrowed APIs on the same line as the statement (not a block comment above):

  Library APIs live in `namespace qt`. Lesson snapshots keep their own copies of the module they introduce, so those local names stay unqualified.

  ```cpp
  // lesson 04 tut04.cpp (startup block)
  qt::Convex_polys world = qt::build_test_world(); // Tutorial 02
  Bsp_tree                              tree  = compile_bsp_node(world, bsp_options); // This tutorial
  qt::Mesh                              mesh  = qt::build_mesh(shown); // Tutorial 02
  ```

  Use the lesson where the function was **introduced** (see [src/doc/architecture.md](../src/doc/architecture.md)), not the folder you are reading. When the call is in the lesson that introduced it, write `// This tutorial` instead of `// Tutorial NN`. Typical origins: `build_test_world` and `build_mesh` (02), `build_shown_polygons` (03), `compile_bsp_node` and `compute_bsp_layout` (04), `compile_bsp_leaf` (05), `build_four_room_hub_world` (08), `csg_scripted_rooms_world` (12). Deeper callbacks and UI handlers omit the tag so the startup block stays the map.

## Don't Repeat Yourself (DRY)

- DRY is important, but it is guidance, not a strict rule.
- **Reader-first pairing**: Pragmatic DRY matches **Reader-first order** in **Code organization** above. Prefer a self-contained workflow or UI pane you can read top-to-bottom over distant abstractions whose only win is deleting a few repeated lines.
- Avoid hasty abstractions: do not generalize too early before patterns are stable.
- Too much DRY can increase coupling by forcing unrelated code through one shared abstraction.
- Prefer readability over clever reuse when repetition is small and explicit code is clearer.
- **When duplication is acceptable**: a few lines repeated across nearby UI or glue code can beat a shared helper if call sites are likely to diverge (different tooltips, widths, or disabled logic) or if extracting would scatter one screen across many symbols. Prefer **locality**: keep a small block self-contained so a reader does not jump to understand one pane. Tutorial snapshots under `tuts/` intentionally repeat code from `src/`.
- **Rule of thumb**: extract when the behavior is **the same and stable** (or when a bug fix must touch N copies); wait when the pattern is still moving. If you extract, prefer a **file-local helper at the bottom of the `.cpp`** (see **Code organization**) over a generic framework.
- Context matters: stronger DRY is often good in monolith/shared-library code; some duplication can be healthier in fast-changing or separated systems.
- Balance DRY with KISS, YAGNI, and overall cognitive load.

## Fail fast

This project uses **fail fast**: detect problems as early as possible. Do not hide programmer mistakes with silent fallbacks (e.g. substituting empty defaults when a required dependency is missing) unless that behavior is an explicit, documented product decision.

Separate **who is responsible** for the fault:

### Programmer errors (use asserts)

Use **`assert`** for conditions that must hold if the code and call patterns are correct:

- Preconditions that callers are required to satisfy (e.g. an object that is always constructed before use in normal app flow).
- Internal invariants, impossible `else` branches after exhaustive handling, index bounds that prove from prior logic.
- "This should never happen" after a switch or state machine where all cases were meant to be covered.

These are **not** expected at runtime in correct usage; they signal a bug to fix. Do not use asserts for user input, files, or the operating system.

### User mistakes and external failures (return errors or status)

Use explicit error paths (`std::string& error`, `bool` returns, status types) for faults that can happen in **valid** programs:

- **User errors**: invalid input or parameters (e.g. an impossible room-size range) - return a clear message.
- **OS, I/O, and GPU**: file missing, **disk full**, permission denied, missing GPU adapter/device, surface configure failure, shader compile errors - return or propagate failure; log or surface a message as the UI already does elsewhere. **Never** assert on these.
- **Geometry / compile stages**: a world that fails sealing, portal, or PVS checks - report through the stage's error string and the existing validation results.

### Quick reference

| Kind of problem                                   | Mechanism                                                      |
| ------------------------------------------------- | -------------------------------------------------------------- |
| Bug, contract violation, impossible branch        | `assert`                                                       |
| User error, I/O, OS, recoverable external failure | `std::string& error`, `bool` return, status type, early return |

## Comments

- Use `//` for line comments.
- Document non-obvious parameters or lifetime requirements (e.g. `// \`device\` must outlive this object`).
- Prefer brief inline comments for non-obvious logic; keep comments in sync with code.

## Source encoding (ASCII only)

- **Comments, string literals, and documentation** in `src/`, `tests/`, and `tuts/` must be **7-bit ASCII** only (code points U+0000 through U+007F), including no UTF-8 byte-order mark. Do not use Unicode punctuation or symbols (e.g. en dash, em dash, ellipsis, arrows, multiplication sign, middle dot, math letters like theta) or curly/smart apostrophes.
- Use ASCII substitutes instead, for example:
  - Ranges: `0-255`, `1-9` (hyphen), not en dash.
  - Punctuation in prose: `-` for dash; `...` for ellipsis; `->` for "maps to" / arrows in comments; plain `'` for apostrophes.
  - Math in comments: spell out (`sqrt(2)`, `theta`) or use ASCII operators (`x` for cross-product context, `*` for multiply).
- After editing `src/`, `tests/`, `tuts/`, or `quake-tech-lib/`, run `python scripts/format_cpp.py <touched paths>` then `python scripts/agent_check.py --style <touched paths>` (ASCII and style). Standalone ASCII: `scripts/check-nonascii-src.ps1` (or `check-nonascii-src.cmd`).
- For AI tools: the same rule is summarized in `agents/conventions/ascii-source.md`.

## C++ usage

- Prefer **`enum class`** for enumerations.
- Use **`std::optional`** where a value may be absent.
- Use **`const`** and **`const&`** for parameters and accessors where appropriate.
- Prefer **glm vector types** (`glm::vec2/vec3/vec4`, `glm::dvec*`) for geometric/color-like grouped values instead of raw C arrays when storing or passing data in project code. Use raw arrays only at API boundaries that require `float*`/`double*` (e.g. some ImGui or WebGPU calls), and convert at the boundary.
- Keep consistent with existing file style (e.g. include order, brace placement) when editing.
