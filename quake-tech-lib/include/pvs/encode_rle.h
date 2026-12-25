#pragma once

// Zero-run-length codec for a leaf visibility bit set (a PVS row). Lesson 05; phases 09-11 write this format to disk,
// so the byte format below is frozen.
//
// A row packs one bit per leaf: leaf j is bit (j % 8) of byte (j / 8), least significant bit first. The row size
// comes from the leaf count (pvs_row_bytes), so no length is stored.
//
// Encoded stream, read left to right:
//   - a non-zero byte is a literal and is copied as-is;
//   - a zero byte is always followed by a count 1-255: 0x00, n means n zero bytes. Longer runs use several pairs
//     (300 zeros: 0x00 0xFF 0x00 0x2D).
// Worst case (zero and non-zero bytes alternate) the stream is about 1.5 times the row size (plus a byte or two for
// very short rows), so RLE does not always pay.

#include <cstddef>
#include <cstdint>
#include <vector>

// Bytes in one row for `leaf_count` leaves (one bit each, rounded up to whole bytes).

namespace qt
{

size_t pvs_row_bytes(size_t leaf_count);

// Bit access on a row sized by pvs_row_bytes. `leaf` must be below 8 * row.size() (asserts).
void pvs_set_bit(std::vector<uint8_t>& row, size_t leaf);
bool pvs_get_bit(const std::vector<uint8_t>& row, size_t leaf);

// Replaces `out` with the encoding of `row`.
void pvs_encode_rle(const std::vector<uint8_t>& row, std::vector<uint8_t>& out);

// Decodes `encoded` into `row`, which must come out exactly `row_bytes` long. Returns false and leaves `row` empty when
// the input is corrupt: a marker with no count, a zero count, output longer or shorter than `row_bytes`. Corrupt input
// is an expected failure (files), so it returns false instead of asserting.
bool pvs_decode_rle(const std::vector<uint8_t>& encoded, size_t row_bytes, std::vector<uint8_t>& row);

} // namespace qt
