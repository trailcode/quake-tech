#include <pvs/set.h> // lesson 07

#include "bsp_compile_leaf.h"
#include "render_world.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

TEST(Portals, PlaceholderSeesEveryLeafIncludingItself)
{
  constexpr size_t k_leaves = 5;
  const qt::Pvs_set    pvs      = qt::pvs_placeholder_all_visible(k_leaves);
  ASSERT_EQ(pvs.leaf_count, k_leaves);
  ASSERT_EQ(pvs.bits.size(), k_leaves * qt::pvs_row_bytes(k_leaves));

  for (uint32_t from = 0; from < k_leaves; ++from)
  {
    for (uint32_t to = 0; to < k_leaves; ++to)
      EXPECT_TRUE(qt::pvs_sees(pvs, from, to)) << from << " -> " << to;

    std::vector<uint32_t> visible;
    qt::pvs_visible_leaves(pvs, from, visible);
    ASSERT_EQ(visible.size(), k_leaves);
    for (uint32_t i = 0; i < k_leaves; ++i)
      EXPECT_EQ(visible[i], i);
  }
}

TEST(Portals, PlaceholderHasNoSpareBitsPastTheLeafCount)
{
  // 9 leaves use 2 bytes per row; bit 9 must stay clear so a decoder cannot invent a 10th leaf.
  const qt::Pvs_set pvs = qt::pvs_placeholder_all_visible(9);
  ASSERT_EQ(qt::pvs_row_stride(pvs), 2u);
  for (size_t row = 0; row < 9; ++row)
    EXPECT_EQ(pvs.bits[row * 2 + 1] & 0xFEu, 0u) << "row " << row;
}

TEST(Portals, EmptyPlaceholderIsEmpty)
{
  const qt::Pvs_set pvs = qt::pvs_placeholder_all_visible(0);
  EXPECT_EQ(pvs.leaf_count, 0u);
  EXPECT_TRUE(pvs.bits.empty());
  std::vector<uint32_t> visible;
  qt::pvs_visible_leaves(pvs, 0, visible);
  EXPECT_TRUE(visible.empty());
}

TEST(Portals, VisibleRangesMatchThePlaceholderOnTheTestWorld)
{
  const qt::Bsp_leaf_tree          tree       = compile_bsp_leaf(qt::build_test_world());
  const std::vector<qt::Index_range> all      = leaf_index_ranges(tree);
  const qt::Pvs_set                pvs        = qt::pvs_placeholder_all_visible(tree.leaves.size());
  const std::vector<qt::Index_range> visible  = leaf_ranges_visible(all, pvs, 0);

  ASSERT_EQ(visible.size(), all.size());
  for (size_t i = 0; i < all.size(); ++i)
  {
    EXPECT_EQ(visible[i].first, all[i].first);
    EXPECT_EQ(visible[i].count, all[i].count);
  }
}

TEST(Portals, SolidCameraLeafDrawsNothing)
{
  const qt::Bsp_leaf_tree            tree = compile_bsp_leaf(qt::build_test_world());
  const std::vector<qt::Index_range> all  = leaf_index_ranges(tree);
  const qt::Pvs_set                  pvs  = qt::pvs_placeholder_all_visible(tree.leaves.size());
  EXPECT_TRUE(leaf_ranges_visible(all, pvs, -1).empty());
  EXPECT_TRUE(leaf_ranges_visible(all, pvs, static_cast<int32_t>(tree.leaves.size())).empty());
}
