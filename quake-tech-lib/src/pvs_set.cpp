#include <pvs/set.h> // lesson 07

#include <cassert>

namespace qt
{

size_t pvs_row_stride(const Pvs_set& pvs)
{
  return pvs_row_bytes(pvs.leaf_count);
}

Pvs_set pvs_placeholder_all_visible(size_t leaf_count)
{
  Pvs_set pvs;
  pvs.leaf_count = leaf_count;
  if (leaf_count == 0)
    return pvs;

  const size_t stride = pvs_row_bytes(leaf_count);
  pvs.bits.assign(leaf_count * stride, 0xFF);
  // Clear the unused high bits of the last byte of every row so a partial final byte does not invent leaves.
  const size_t used_bits = leaf_count % 8;
  if (used_bits != 0)
  {
    const uint8_t mask = static_cast<uint8_t>((1u << used_bits) - 1u);
    for (size_t row = 0; row < leaf_count; ++row)
      pvs.bits[row * stride + (stride - 1)] = mask;
  }
  return pvs;
}

bool pvs_sees(const Pvs_set& pvs, uint32_t from, uint32_t to)
{
  assert(from < pvs.leaf_count && to < pvs.leaf_count && "pvs_sees leaf out of range");
  const size_t  byte = from * pvs_row_stride(pvs) + (to / 8u);
  const uint8_t bit  = static_cast<uint8_t>(1u << (to % 8u));
  return (pvs.bits[byte] & bit) != 0;
}

void pvs_visible_leaves(const Pvs_set& pvs, uint32_t from, std::vector<uint32_t>& out)
{
  out.clear();
  if (from >= pvs.leaf_count)
    return;

  const size_t stride = pvs_row_stride(pvs);
  const size_t base   = from * stride;
  for (uint32_t leaf = 0; leaf < pvs.leaf_count; ++leaf)
  {
    // Inline the bit test so we do not copy a row for every leaf.
    const size_t  byte = base + (leaf / 8u);
    const uint8_t bit  = static_cast<uint8_t>(1u << (leaf % 8u));
    if ((pvs.bits[byte] & bit) != 0)
      out.push_back(leaf);
  }
}

} // namespace qt
