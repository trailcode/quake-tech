# `pvs/set` (`quake-tech-lib/include/pvs/set.h`, `quake-tech-lib/src/pvs_set.cpp`; lesson 06 keeps `pvs_set.*`)

Per-leaf Potential Visibility Set container. Lesson: [06-portal-generation.md](../../docs/tutorials/06-portal-generation.md). CPU-only. Bit packing matches [pvs_encode_rle.md](pvs_encode_rle.md) (LSB first). Lesson 06 fills a placeholder where every leaf sees every leaf; lesson 09 replaces it with the real calculator. `render_world` is the consumer either way.

## API

| Member                                    | Purpose                                                                  |
| ----------------------------------------- | ------------------------------------------------------------------------ |
| `Pvs_set { leaf_count, bits }`            | `leaf_count` rows of `pvs_row_bytes(leaf_count)` each, stored contiguous |
| `pvs_row_stride(pvs)`                     | Bytes in one row (0 when there are no leaves)                            |
| `pvs_placeholder_all_visible(leaf_count)` | Every leaf sees every leaf; unused high bits of the last byte stay clear |
| `pvs_sees(pvs, from, to)`                 | True when leaf `from` can see leaf `to`                                  |
| `pvs_visible_leaves(pvs, from, out)`      | Ascending list of leaves `from` can see; `out` is cleared first          |

## Rules

- Row `i` starts at `bits[i * stride]`. Bit `j` of that row is bit `(j % 8)` of byte `(j / 8)`.
- The placeholder writes `0xFF` into every used bit and clears the spare high bits of a partial final byte, so a decoder cannot invent leaves past `leaf_count`.
- `pvs_visible_leaves` with `from` out of range leaves `out` empty (same as a solid camera leaf for the viewer).

## Used by

`leaf_ranges_visible` in [render_world.md](render_world.md), and the ImGui "PVS draws N of M leaves" line in `src/main.cpp` / `tutNN.cpp`. Each leaf's `pvs_row` is set to its own index when the placeholder is built.

## Direction

Lesson 09 writes real rows (then RLE-compresses them for save/load in lesson 10). The container interface stays; only the producer changes.
