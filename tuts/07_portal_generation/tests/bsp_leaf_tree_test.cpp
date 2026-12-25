#include <bsp/leaf_tree.h> // lesson 05

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace
{
qt::Convex_polygon quad_at_(float x, float y, float z, float size)
{
  qt::Convex_polygon p;
  p.vertices = {{x, y, z}, {x + size, y, z}, {x + size, y + size, z}, {x, y + size, z}};
  return p;
}
} // namespace

TEST(BspLeafTree, ChildLinksCarryTheirKind)
{
  EXPECT_EQ(qt::bsp_child_solid().kind, qt::Bsp_child_kind::solid);
  EXPECT_EQ(qt::bsp_child_node(3).kind, qt::Bsp_child_kind::node);
  EXPECT_EQ(qt::bsp_child_node(3).index, 3u);
  EXPECT_EQ(qt::bsp_child_leaf(7).kind, qt::Bsp_child_kind::leaf);
  EXPECT_EQ(qt::bsp_child_leaf(7).index, 7u);

  // The same index means different things for a node and a leaf, so the kind must be compared, not the index.
  EXPECT_NE(qt::bsp_child_node(2).kind, qt::bsp_child_leaf(2).kind);
}

TEST(BspLeafTree, NewNodesAndTreesStartSolidAndPlaneZero)
{
  const qt::Bsp_leaf_node node;
  EXPECT_EQ(node.plane, 0u);
  EXPECT_EQ(node.front.kind, qt::Bsp_child_kind::solid);
  EXPECT_EQ(node.back.kind, qt::Bsp_child_kind::solid);

  const qt::Bsp_leaf_tree tree;
  EXPECT_TRUE(tree.nodes.empty());
  EXPECT_TRUE(tree.leaves.empty());
  EXPECT_EQ(tree.root.kind, qt::Bsp_child_kind::solid);
}

TEST(BspLeafTree, LeafHasNoPvsRowUntilOneIsAssigned)
{
  const qt::Bsp_leaf leaf;
  EXPECT_EQ(leaf.pvs_row, qt::c_no_pvs_row);
}

TEST(BspLeafTree, LeafBoundsCoverItsOwnPolygonsOnly)
{
  // Three polygons; the leaf owns the middle two (indices 1 and 2). The first sits far away and must not count.
  const std::vector<qt::Convex_polygon> polygons = {
      quad_at_(-50.0f, -50.0f, 0.0f, 1.0f),
      quad_at_(1.0f, 2.0f, 0.0f, 3.0f), // x 1..4, y 2..5
      quad_at_(2.0f, 1.0f, 4.0f, 1.0f), // x 2..3, y 1..2, z 4
  };

  qt::Bsp_leaf leaf;
  leaf.first_polygon = 1;
  leaf.polygon_count = 2;
  qt::bsp_leaf_set_bounds(leaf, polygons);

  EXPECT_EQ(leaf.bounds_min, glm::vec3(1.0f, 1.0f, 0.0f));
  EXPECT_EQ(leaf.bounds_max, glm::vec3(4.0f, 5.0f, 4.0f));
}

TEST(BspLeafTree, LeafWithNoPolygonsHasZeroBounds)
{
  const std::vector<qt::Convex_polygon> polygons = {quad_at_(5.0f, 5.0f, 5.0f, 1.0f)};
  qt::Bsp_leaf                          leaf;
  leaf.first_polygon = 0;
  leaf.polygon_count = 0;
  qt::bsp_leaf_set_bounds(leaf, polygons);

  EXPECT_EQ(leaf.bounds_min, glm::vec3(0.0f));
  EXPECT_EQ(leaf.bounds_max, glm::vec3(0.0f));
}
