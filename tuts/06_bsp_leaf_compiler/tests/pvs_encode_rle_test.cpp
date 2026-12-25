#include <pvs/encode_rle.h> // lesson 05

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace
{
// Encode, decode, and check the row comes back byte for byte.
void expect_round_trip_(const std::vector<uint8_t>& row)
{
  std::vector<uint8_t> encoded;
  qt::pvs_encode_rle(row, encoded);

  std::vector<uint8_t> decoded;
  ASSERT_TRUE(qt::pvs_decode_rle(encoded, row.size(), decoded));
  EXPECT_EQ(decoded, row);
}
} // namespace

TEST(Pvs, RowBytesRoundUpToWholeBytes)
{
  EXPECT_EQ(qt::pvs_row_bytes(0), 0u);
  EXPECT_EQ(qt::pvs_row_bytes(1), 1u);
  EXPECT_EQ(qt::pvs_row_bytes(8), 1u);
  EXPECT_EQ(qt::pvs_row_bytes(9), 2u);
  EXPECT_EQ(qt::pvs_row_bytes(1024), 128u);
}

TEST(Pvs, BitsAreLeastSignificantFirst)
{
  std::vector<uint8_t> row(qt::pvs_row_bytes(12), 0);
  qt::pvs_set_bit(row, 0);
  qt::pvs_set_bit(row, 9);
  EXPECT_EQ(row[0], 0x01);
  EXPECT_EQ(row[1], 0x02);
  EXPECT_TRUE(qt::pvs_get_bit(row, 0));
  EXPECT_TRUE(qt::pvs_get_bit(row, 9));
  EXPECT_FALSE(qt::pvs_get_bit(row, 1));
  EXPECT_FALSE(qt::pvs_get_bit(row, 8));
}

TEST(Pvs, EmptyRowRoundTripsToEmpty)
{
  std::vector<uint8_t> encoded;
  qt::pvs_encode_rle({}, encoded);
  EXPECT_TRUE(encoded.empty());

  std::vector<uint8_t> decoded = {1, 2, 3};
  EXPECT_TRUE(qt::pvs_decode_rle({}, 0, decoded));
  EXPECT_TRUE(decoded.empty());
}

TEST(Pvs, AllZerosBecomeOneMarker)
{
  const std::vector<uint8_t> row(10, 0);
  std::vector<uint8_t>       encoded;
  qt::pvs_encode_rle(row, encoded);
  EXPECT_EQ(encoded, (std::vector<uint8_t>{0x00, 10}));
  expect_round_trip_(row);
}

TEST(Pvs, AllOnesAreCopiedLiterally)
{
  const std::vector<uint8_t> row(10, 0xFF);
  std::vector<uint8_t>       encoded;
  qt::pvs_encode_rle(row, encoded);
  EXPECT_EQ(encoded, row);
  expect_round_trip_(row);
}

TEST(Pvs, AlternatingBytesCostOneAndAHalfTimesTheRow)
{
  std::vector<uint8_t> row;
  for (int i = 0; i < 20; ++i)
    row.push_back(i % 2 == 0 ? uint8_t{0xFF} : uint8_t{0x00});
  expect_round_trip_(row);

  std::vector<uint8_t> encoded;
  qt::pvs_encode_rle(row, encoded);
  EXPECT_EQ(encoded.size(), 30u); // 10 literals, 10 zero runs of length 1 (two bytes each)
}

TEST(Pvs, SingleZeroBytesBetweenLiteralsRoundTrip)
{
  expect_round_trip_({0x00, 0x80, 0x00, 0x00, 0x01, 0x00});
}

TEST(Pvs, RunOf255IsOneMarkerAndRunOf256IsTwo)
{
  std::vector<uint8_t> encoded;
  qt::pvs_encode_rle(std::vector<uint8_t>(255, 0), encoded);
  EXPECT_EQ(encoded, (std::vector<uint8_t>{0x00, 0xFF}));

  qt::pvs_encode_rle(std::vector<uint8_t>(256, 0), encoded);
  EXPECT_EQ(encoded, (std::vector<uint8_t>{0x00, 0xFF, 0x00, 0x01}));
  expect_round_trip_(std::vector<uint8_t>(256, 0));
}

TEST(Pvs, RunsLongerThanTheMarkerWidthSplitIntoSeveralMarkers)
{
  const std::vector<uint8_t> row(1000, 0);
  std::vector<uint8_t>       encoded;
  qt::pvs_encode_rle(row, encoded);
  // 255 + 255 + 255 + 235
  EXPECT_EQ(encoded, (std::vector<uint8_t>{0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xEB}));
  expect_round_trip_(row);
}

TEST(Pvs, SparseRowOfAThousandLeavesIsSmall)
{
  // Three leaves visible out of 1024: one literal byte, a long zero run, one more literal, another run.
  std::vector<uint8_t> row(qt::pvs_row_bytes(1024), 0);
  qt::pvs_set_bit(row, 5);
  qt::pvs_set_bit(row, 300);
  qt::pvs_set_bit(row, 1000);

  std::vector<uint8_t> encoded;
  qt::pvs_encode_rle(row, encoded);
  EXPECT_LT(encoded.size(), 16u);
  expect_round_trip_(row);
}

TEST(Pvs, RandomRowsRoundTripAtEveryDensity)
{
  std::mt19937                          rng(2026);
  std::uniform_int_distribution<int>    size(0, 300);
  std::uniform_int_distribution<int>    byte(0, 255);
  std::uniform_real_distribution<float> density(0.0f, 1.0f);

  for (int trial = 0; trial < 2000; ++trial)
  {
    const float          p = density(rng);
    std::vector<uint8_t> row(static_cast<size_t>(size(rng)));
    for (uint8_t& b : row)
      b = (density(rng) < p) ? static_cast<uint8_t>(byte(rng)) : uint8_t{0};

    std::vector<uint8_t> encoded;
    qt::pvs_encode_rle(row, encoded);
    // Never more than 1.5x the row plus a little (the worst case is alternating zero and non-zero bytes).
    EXPECT_LE(encoded.size(), row.size() + row.size() / 2 + 2);
    expect_round_trip_(row);
  }
}

TEST(Pvs, DecodeRejectsAMarkerWithNoCount)
{
  std::vector<uint8_t> row;
  EXPECT_FALSE(qt::pvs_decode_rle({0x00}, 1, row));
  EXPECT_TRUE(row.empty());
  EXPECT_FALSE(qt::pvs_decode_rle({0x01, 0x00}, 2, row));
}

TEST(Pvs, DecodeRejectsAZeroCount)
{
  std::vector<uint8_t> row;
  EXPECT_FALSE(qt::pvs_decode_rle({0x00, 0x00}, 1, row));
  EXPECT_TRUE(row.empty());
}

TEST(Pvs, DecodeRejectsOutputLongerThanTheRow)
{
  std::vector<uint8_t> row;
  EXPECT_FALSE(qt::pvs_decode_rle({0x00, 0x05}, 4, row));
  EXPECT_TRUE(row.empty());
  EXPECT_FALSE(qt::pvs_decode_rle({0xAB, 0xCD, 0xEF}, 2, row));
  EXPECT_TRUE(row.empty());
}

TEST(Pvs, DecodeRejectsOutputShorterThanTheRow)
{
  std::vector<uint8_t> row;
  EXPECT_FALSE(qt::pvs_decode_rle({0xAB}, 2, row));
  EXPECT_TRUE(row.empty());
}

TEST(Pvs, DecodeOfRandomGarbageIsSafeAndHonest)
{
  std::mt19937                       rng(7);
  std::uniform_int_distribution<int> size(0, 40);
  std::uniform_int_distribution<int> byte(0, 255);

  for (int trial = 0; trial < 5000; ++trial)
  {
    std::vector<uint8_t> encoded(static_cast<size_t>(size(rng)));
    for (uint8_t& b : encoded)
      b = static_cast<uint8_t>(byte(rng));
    const size_t row_bytes = static_cast<size_t>(size(rng));

    std::vector<uint8_t> row;
    if (qt::pvs_decode_rle(encoded, row_bytes, row))
      EXPECT_EQ(row.size(), row_bytes);
    else
      EXPECT_TRUE(row.empty());
  }
}
