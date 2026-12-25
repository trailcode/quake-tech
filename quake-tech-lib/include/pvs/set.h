#pragma once

// Per-leaf Potential Visibility Set container (lesson 07). Pure CPU: no WebGPU.
//
// A Pvs_set holds one bit row per leaf: bit j of row i means "leaf i can possibly see leaf j". The bit packing matches
// pvs_encode_rle (LSB first). Lesson 07 fills a placeholder where every leaf sees every leaf. Lesson 10 replaces that
// with the real calculator; render_world is the consumer either way.

#include <pvs/encode_rle.h> // lesson 05

#include <cstddef>
#include <cstdint>
#include <vector>

namespace qt
{

struct Pvs_set
{
  size_t               leaf_count{0};
  std::vector<uint8_t> bits; // leaf_count rows of pvs_row_bytes(leaf_count) each, contiguous
};

// Bytes in one row of `pvs` (0 when there are no leaves).
size_t pvs_row_stride(const Pvs_set& pvs);

// A set where every leaf sees every leaf (including itself). Empty when leaf_count is 0.
Pvs_set pvs_placeholder_all_visible(size_t leaf_count);

// True when leaf `from` can see leaf `to`. Both must be below leaf_count (asserted).
bool pvs_sees(const Pvs_set& pvs, uint32_t from, uint32_t to);

// Append every leaf that `from` can see, in ascending index order. `out` is cleared first. Empty when `from` is out of
// range or the set has no leaves.
void pvs_visible_leaves(const Pvs_set& pvs, uint32_t from, std::vector<uint32_t>& out);

} // namespace qt
