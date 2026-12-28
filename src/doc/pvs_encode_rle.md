# `pvs/encode_rle` (`quake-tech-lib/include/pvs/encode_rle.h`, `quake-tech-lib/src/encode_rle.cpp`; lesson 06 keeps `pvs_encode_rle.*`)

Zero-run-length codec for a leaf visibility bit set (a PVS row). Lesson: [06-bsp-leaf-compiler.md](../../docs/tutorials/06-bsp-leaf-compiler.md). Phases 08-10 (PVS calculation, the RLE stream per leaf, world file) use this format unchanged.

## API

| Member                                    | Purpose                                                                      |
| ----------------------------------------- | ---------------------------------------------------------------------------- |
| `pvs_row_bytes(leaf_count)`               | Bytes in one row: one bit per leaf, rounded up to whole bytes                |
| `pvs_set_bit(row, leaf)`                  | Sets leaf's bit (asserts the leaf fits the row)                              |
| `pvs_get_bit(row, leaf)`                  | Reads leaf's bit                                                             |
| `pvs_encode_rle(row, out)`                | Replaces `out` with the encoded row                                          |
| `pvs_decode_rle(encoded, row_bytes, row)` | Fills `row` and returns `true`; returns `false` (row empty) on corrupt input |

## Byte format (frozen)

- Bit layout: leaf `j` is bit `j % 8` of byte `j / 8`, least significant bit first.
- A **non-zero byte** is a literal and is copied as-is.
- A **zero byte** is never written alone. It is always `0x00` followed by a **count** `n` from 1 to 255, meaning `n` zero bytes.
- A run longer than 255 zero bytes is several `0x00 n` pairs. Examples: 255 zeros = `00 FF`; 256 = `00 FF 00 01`; 300 = `00 FF 00 2D`; 1000 = `00 FF 00 FF 00 FF 00 EB`.
- No length header. The decoder learns the row size from the leaf count.

## Rules

- Encoding is one linear pass. Decoding is one linear pass and reserves `row_bytes` up front.
- The decoder rejects: a `0x00` with no count after it, a count of 0, output that would exceed `row_bytes`, and output that ends short of `row_bytes`. Each is a `false` return, never an assert, because the input can come from a file.
- Worst case (zero and non-zero bytes alternate) the stream is about 1.5 times the row, plus a byte or two for very short rows. The random-row test checks the bound `row + row / 2 + 2`.

## Used by

Nothing draws with it yet. Lessons 10 (`write_leaf_pvs`) and 10 (`world_io`) call it. The tests are in `tests/pvs_encode_rle_test.cpp` (suite `Pvs`).
