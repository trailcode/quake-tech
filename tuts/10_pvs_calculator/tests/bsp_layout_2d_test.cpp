#include <ui/bsp_layout_2d.h> // lesson 04
#include <world/test.h>       // lesson 02

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
qt::Bsp_tree compile_world_(float weight)
{
  qt::Bsp_options options;
  options.balance_weight = weight;
  return qt::compile_bsp_node(qt::build_test_world(), options);
}
} // namespace

TEST(BspLayout, NoGeometryIsOneLoneTerminator)
{
  const qt::Bsp_tree   tree   = qt::compile_bsp_node({});
  const qt::Bsp_layout layout = qt::compute_bsp_layout(tree);
  EXPECT_TRUE(layout.node_pos.empty());
  ASSERT_EQ(layout.terminators.size(), 1u);
  EXPECT_EQ(layout.terminators[0].parent, -1);
  EXPECT_FALSE(layout.terminators[0].solid);
  EXPECT_EQ(layout.rows, 1u);
  EXPECT_FLOAT_EQ(layout.width_slots, 1.0f);
}

TEST(BspLayout, OnePolygonIsARootOverTwoTerminators)
{
  qt::Convex_poly floor;
  floor.vertices              = {{0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}};
  const qt::Bsp_tree   tree   = qt::compile_bsp_node({floor});
  const qt::Bsp_layout layout = qt::compute_bsp_layout(tree);

  ASSERT_EQ(layout.node_pos.size(), 1u);
  ASSERT_EQ(layout.terminators.size(), 2u);
  EXPECT_EQ(layout.rows, 2u);
  EXPECT_FLOAT_EQ(layout.width_slots, 2.0f);
  EXPECT_FLOAT_EQ(layout.node_pos[0].x, 0.5f);
  EXPECT_FLOAT_EQ(layout.node_pos[0].y, 0.0f);

  // Front (empty) on the left, back (solid) on the right.
  EXPECT_FALSE(layout.terminators[0].solid);
  EXPECT_FALSE(layout.terminators[0].is_back);
  EXPECT_TRUE(layout.terminators[1].solid);
  EXPECT_TRUE(layout.terminators[1].is_back);
  EXPECT_LT(layout.terminators[0].pos.x, layout.terminators[1].pos.x);
}

TEST(BspLayout, TestWorldLayoutIsConsistentForEveryBalanceWeight)
{
  for (float weight : {0.0f, 0.5f, 2.0f})
  {
    const qt::Bsp_tree   tree   = compile_world_(weight);
    const qt::Bsp_layout layout = qt::compute_bsp_layout(tree);

    ASSERT_EQ(layout.node_pos.size(), tree.nodes.size());
    EXPECT_EQ(layout.terminators.size(), tree.stats.empty_terminators + tree.stats.solid_terminators);
    EXPECT_FLOAT_EQ(layout.width_slots, static_cast<float>(layout.terminators.size()));

    // Terminators take consecutive slots 0, 1, 2, ... left to right, so nothing overlaps.
    for (size_t i = 0; i < layout.terminators.size(); ++i)
      EXPECT_FLOAT_EQ(layout.terminators[i].pos.x, static_cast<float>(i)) << "weight " << weight;

    // Rows follow depth, and every node sits over the midpoint of its children.
    auto child_pos = [&](int32_t child, int32_t parent, bool is_back) -> glm::vec2
    {
      if (child >= 0)
        return layout.node_pos[static_cast<size_t>(child)];

      for (const qt::Bsp_layout_terminator& t : layout.terminators)
      {
        if (t.parent == parent && t.is_back == is_back)
          return t.pos;
      }
      ADD_FAILURE() << "terminator not found";
      return glm::vec2(0.0f);
    };

    for (size_t n = 0; n < tree.nodes.size(); ++n)
    {
      const qt::Bsp_node& node = tree.nodes[n];
      EXPECT_FLOAT_EQ(layout.node_pos[n].y, static_cast<float>(node.depth - 1)); // root is depth 1, row 0
      const glm::vec2 f = child_pos(node.front, static_cast<int32_t>(n), false);
      const glm::vec2 b = child_pos(node.back, static_cast<int32_t>(n), true);
      EXPECT_FLOAT_EQ(layout.node_pos[n].x, 0.5f * (f.x + b.x));
      EXPECT_LT(f.x, b.x); // the front subtree is entirely left of the back subtree
      EXPECT_FLOAT_EQ(f.y, layout.node_pos[n].y + 1.0f);
      EXPECT_FLOAT_EQ(b.y, layout.node_pos[n].y + 1.0f);
    }

    // The deepest terminator hangs one row below the deepest node.
    EXPECT_EQ(layout.rows, tree.stats.max_depth + 1);
  }
}
