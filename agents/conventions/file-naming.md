# Source file naming (broad then detail)

Use this when adding or renaming files under `src/` and `tests/`.

## Rule

Stem names are **snake_case** with **broad scope first**, then **more specific** parts, separated by `_`:

`{kind}_{detail}` or `{kind}_{detail}_{more}`

Examples:

| Prefer               | Avoid (detail first) |
| -------------------- | -------------------- |
| `bsp_compile_leaf.*` | `leaf_bsp_compile.*` |
| `portal_clip.*`      | `clip_portal.*`      |
| `pvs_encode_rle.*`   | `rle_pvs_encode.*`   |
| `csg_clip.*`         | `clip_csg.*`         |

Same order for matching types / functions when they mirror the file (e.g. `Portal_clip`, `clip_portal_to_tree`).

## Why

Grouping by kind (`bsp_*`, `portal_*`, `pvs_*`, `csg_*`) sorts and filters together in the IDE and makes the role obvious before the domain.

## Do not

- Do not rename `third_party/` or upstream names.
- Prefer not to churn unrelated existing names in the same change; fix when you touch that area.
