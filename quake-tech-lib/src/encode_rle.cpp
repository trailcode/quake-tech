#include <pvs/encode_rle.h> // lesson 05

#include <cassert>

namespace qt
{

namespace
{
constexpr size_t c_max_zero_run = 255; // the count is one byte

// Clears `row` and reports failure: corrupt input never leaves a half-decoded row behind.
bool corrupt_(std::vector<uint8_t>& row)
{
  row.clear();
  return false;
}
} // namespace

size_t pvs_row_bytes(size_t leaf_count)
{
  return (leaf_count + 7) / 8;
}

void pvs_set_bit(std::vector<uint8_t>& row, size_t leaf)
{
  assert(leaf / 8 < row.size());
  row[leaf / 8] = static_cast<uint8_t>(row[leaf / 8] | (1u << (leaf % 8)));
}

bool pvs_get_bit(const std::vector<uint8_t>& row, size_t leaf)
{
  assert(leaf / 8 < row.size());
  return ((row[leaf / 8] >> (leaf % 8)) & 1u) != 0;
}

void pvs_encode_rle(const std::vector<uint8_t>& row, std::vector<uint8_t>& out)
{
  out.clear();
  for (size_t i = 0; i < row.size();)
  {
    if (row[i] != 0)
    {
      out.push_back(row[i]);
      ++i;
    }
    else
    {
      // A run of zeros, capped at one marker's count. Longer runs continue with the next marker.
      size_t run = 0;
      while (i + run < row.size() && row[i + run] == 0 && run < c_max_zero_run)
        ++run;
      out.push_back(0);
      out.push_back(static_cast<uint8_t>(run));
      i += run;
    }
  }
}

bool pvs_decode_rle(const std::vector<uint8_t>& encoded, size_t row_bytes, std::vector<uint8_t>& row)
{
  row.clear();
  row.reserve(row_bytes);
  for (size_t i = 0; i < encoded.size();)
  {
    if (encoded[i] != 0)
    {
      if (row.size() >= row_bytes)
        return corrupt_(row);

      row.push_back(encoded[i]);
      ++i;
    }
    else
    {
      if (i + 1 >= encoded.size())
        return corrupt_(row); // marker with no count

      const size_t count = encoded[i + 1];
      if (count == 0 || row.size() + count > row_bytes)
        return corrupt_(row);

      row.insert(row.end(), count, uint8_t{0});
      i += 2;
    }
  }

  if (row.size() != row_bytes)
    return corrupt_(row);

  return true;
}

} // namespace qt
