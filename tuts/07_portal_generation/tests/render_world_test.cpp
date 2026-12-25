#include "bsp_compile_leaf.h"
#include "render_world.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

TEST(RenderWorld, LeafRangesTileTheTriangleList)
{
  const qt::Bsp_leaf_tree tree   = compile_bsp_leaf(qt::build_test_world());
  const qt::Mesh          mesh   = qt::build_mesh(tree.polygons);
  const auto          ranges = leaf_index_ranges(tree);

  ASSERT_EQ(ranges.size(), tree.leaves.size());
  uint32_t next  = 0;
  uint32_t total = 0;
  for (size_t leaf = 0; leaf < ranges.size(); ++leaf)
  {
    EXPECT_EQ(ranges[leaf].first, next) << "leaf " << leaf << " does not start where the last one ended";
    next = ranges[leaf].first + ranges[leaf].count;
    total += ranges[leaf].count;
  }
  EXPECT_EQ(total, mesh.triangle_indices.size());
  EXPECT_EQ(total % 3u, 0u);
}

TEST(RenderWorld, LeafRangeHasThreeIndicesPerFanTriangle)
{
  const qt::Bsp_leaf_tree tree   = compile_bsp_leaf(qt::build_test_world());
  const auto          ranges = leaf_index_ranges(tree);
  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    const qt::Bsp_leaf& info     = tree.leaves[leaf];
    uint32_t        expected = 0;
    for (uint32_t k = 0; k < info.polygon_count; ++k)
      expected += 3u * static_cast<uint32_t>(tree.polygons[info.first_polygon + k].vertices.size() - 2);
    EXPECT_EQ(ranges[leaf].count, expected) << "leaf " << leaf;
  }
}

TEST(RenderWorld, LeafRangeOnlyReferencesThatLeafsVertices)
{
  const qt::Bsp_leaf_tree tree   = compile_bsp_leaf(qt::build_test_world());
  const qt::Mesh          mesh   = qt::build_mesh(tree.polygons);
  const auto          ranges = leaf_index_ranges(tree);
  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    // Positions of this leaf's polygon vertices. Every index in the leaf's range must point at one of them.
    std::vector<glm::vec3> own;
    const qt::Bsp_leaf&        info = tree.leaves[leaf];
    for (uint32_t k = 0; k < info.polygon_count; ++k)
    {
      for (const glm::vec3& v : tree.polygons[info.first_polygon + k].vertices)
        own.push_back(v);
    }
    for (uint32_t k = ranges[leaf].first; k < ranges[leaf].first + ranges[leaf].count; ++k)
    {
      const glm::vec3 p     = mesh.vertices[mesh.triangle_indices[k]].position;
      bool            found = false;
      for (const glm::vec3& v : own)
        found = found || (glm::length(v - p) < 1e-5f);
      EXPECT_TRUE(found) << "leaf " << leaf << " index " << k << " uses a vertex from another leaf";
      if (!found)
        return;
    }
  }
}

TEST(RenderWorld, NeighbouringLeafColorsDiffer)
{
  for (uint32_t i = 0; i < 32; ++i)
  {
    const glm::vec3 a = leaf_debug_color(i);
    const glm::vec3 b = leaf_debug_color(i + 1);
    EXPECT_GT(glm::length(a - b), 0.2f) << "leaves " << i << " and " << i + 1;
    for (int c = 0; c < 3; ++c)
    {
      EXPECT_GE(a[c], 0.0f);
      EXPECT_LE(a[c], 1.0f);
    }
  }
}

TEST(RenderWorld, ColorByLeafPaintsEachLeafOneColor)
{
  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(qt::build_test_world());

  const std::vector<qt::Convex_polygon> colored = leaf_polygons(tree, true);
  ASSERT_EQ(colored.size(), tree.polygons.size());
  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    const qt::Bsp_leaf& info = tree.leaves[leaf];
    for (uint32_t k = 0; k < info.polygon_count; ++k)
      EXPECT_EQ(colored[info.first_polygon + k].color, leaf_debug_color(static_cast<uint32_t>(leaf)));
  }

  // Geometry is unchanged; only colors move.
  for (size_t i = 0; i < colored.size(); ++i)
    EXPECT_EQ(colored[i].vertices.size(), tree.polygons[i].vertices.size());

  const std::vector<qt::Convex_polygon> plain = leaf_polygons(tree, false);
  ASSERT_EQ(plain.size(), tree.polygons.size());
  for (size_t i = 0; i < plain.size(); ++i)
    EXPECT_EQ(plain[i].color, tree.polygons[i].color);
}

TEST(RenderWorld, HiddenLeafPolygonsExcludeVisible)
{
  const qt::Bsp_leaf_tree tree   = compile_bsp_leaf(qt::build_test_world());
  const auto          ranges = leaf_index_ranges(tree);
  ASSERT_GE(tree.leaves.size(), 2u);
  ASSERT_EQ(ranges.size(), tree.leaves.size());

  const std::vector<qt::Index_range> visible{ranges[0]};
  const glm::vec3                color(0.25f, 0.45f, 0.95f);
  const auto                     hidden = hidden_leaf_polygons(tree, ranges, &visible, color);

  size_t expected = 0;
  for (size_t leaf = 1; leaf < tree.leaves.size(); ++leaf)
    expected += tree.leaves[leaf].polygon_count;
  ASSERT_EQ(hidden.size(), expected);
  for (const qt::Convex_polygon& poly : hidden)
    EXPECT_EQ(poly.color, color);

  const auto all_hidden = hidden_leaf_polygons(tree, ranges, nullptr, color);
  EXPECT_EQ(all_hidden.size(), tree.polygons.size());
}
