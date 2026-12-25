#include "bsp_compile_leaf.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace
{
const std::vector<float> c_weights = {0.0f, 0.5f, 2.0f};

// Closed axis-aligned box with every face normal pointing out, so the space outside it is empty.
std::vector<qt::Convex_polygon> make_box_(const glm::vec3& lo, const glm::vec3& hi)
{
  std::vector<qt::Convex_polygon> faces;
  for (int axis = 0; axis < 3; ++axis)
  {
    const int u = (axis + 1) % 3;
    const int v = (axis + 2) % 3;
    for (int side = 0; side < 2; ++side)
    {
      const float c = (side == 1) ? hi[axis] : lo[axis];
      const float us[4] = {lo[u], hi[u], hi[u], lo[u]};
      const float vs[4] = {lo[v], lo[v], hi[v], hi[v]};
      qt::Convex_polygon face;
      for (int k = 0; k < 4; ++k)
      {
        glm::vec3 p{0.0f};
        p[axis] = c;
        p[u]    = us[k];
        p[v]    = vs[k];
        face.vertices.push_back(p);
      }
      glm::vec3 outward{0.0f};
      outward[axis] = (side == 1) ? 1.0f : -1.0f;
      if (glm::dot(face.normal(), outward) < 0.0f)
        std::reverse(face.vertices.begin(), face.vertices.end());
      faces.push_back(face);
    }
  }
  return faces;
}

float total_area_(const std::vector<qt::Convex_polygon>& polygons)
{
  float sum = 0.0f;
  for (const qt::Convex_polygon& polygon : polygons)
    sum += polygon.area();
  return sum;
}
} // namespace

TEST(BspLeaf, EveryWeightGivesAValidTree)
{
  for (float weight : c_weights)
  {
    Bsp_leaf_options options;
    options.balance_weight = weight;
    const qt::Bsp_leaf_tree tree = compile_bsp_leaf(qt::build_test_world(), options);
    std::string         error;
    EXPECT_TRUE(validate_bsp_leaf(tree, error)) << "weight " << weight << ": " << error;
  }
}

TEST(BspLeaf, StatsMatchTheWorld)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);

  EXPECT_EQ(tree.stats.polygons_in, world.size());
  EXPECT_EQ(tree.stats.polygons_out, tree.polygons.size());
  EXPECT_EQ(tree.stats.node_count, tree.nodes.size());
  EXPECT_EQ(tree.stats.leaf_count, tree.leaves.size());
  EXPECT_GT(tree.stats.split_count, 0u); // pillars cut room faces
  EXPECT_GE(tree.leaves.size(), 2u);     // at least one leaf per room
}

TEST(BspLeaf, LeafPolygonsKeepTheWholeSurface)
{
  // Every face of the test world faces empty space, so no piece may be dropped. Splits keep area, so the leaves
  // hold exactly the input's total area.
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const float                       input = total_area_(world);
  for (float weight : c_weights)
  {
    Bsp_leaf_options options;
    options.balance_weight = weight;
    const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world, options);
    EXPECT_NEAR(total_area_(tree.polygons), input, 1e-3f * input) << "weight " << weight;
  }
}

TEST(BspLeaf, ClosedBoxCompilesAndKeepsAllSixFaces)
{
  const std::vector<qt::Convex_polygon> box = make_box_(glm::vec3(0.0f), glm::vec3(2.0f, 3.0f, 4.0f));
  const float                       box_area = 2.0f * (2.0f * 3.0f + 2.0f * 4.0f + 3.0f * 4.0f);
  for (float weight : c_weights)
  {
    Bsp_leaf_options options;
    options.balance_weight = weight;
    const qt::Bsp_leaf_tree tree = compile_bsp_leaf(box, options);
    std::string         error;
    EXPECT_TRUE(validate_bsp_leaf(tree, error)) << "weight " << weight << ": " << error;
    EXPECT_NEAR(total_area_(tree.polygons), box_area, 1e-4f) << "weight " << weight;
  }
}

TEST(BspLeaf, CallerUsedFlagsAreIgnored)
{
  // The compiler owns the used flag. Input that arrives marked used must compile the same as clean input.
  std::vector<qt::Convex_polygon> world = qt::build_test_world();
  for (qt::Convex_polygon& polygon : world)
    polygon.used_as_splitter = true;

  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world);
  std::string         error;
  EXPECT_TRUE(validate_bsp_leaf(tree, error)) << error;
  EXPECT_EQ(tree.stats.polygons_in, world.size());
}

TEST(BspLeaf, ChooseSplitterSkipsUsedPolygons)
{
  std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const size_t                first = choose_leaf_splitter(world, 0.5f);
  ASSERT_LT(first, world.size());

  // Use up the winner. The next choice must be a different, unused polygon.
  world[first].used_as_splitter = true;
  const size_t second = choose_leaf_splitter(world, 0.5f);
  ASSERT_LT(second, world.size());
  EXPECT_NE(second, first);
  EXPECT_FALSE(world[second].used_as_splitter);
}

TEST(BspLeaf, ChooseSplitterPicksTheOnlyUnusedPolygon)
{
  std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const size_t                only  = 7;
  for (size_t i = 0; i < world.size(); ++i)
    world[i].used_as_splitter = (i != only);
  EXPECT_EQ(choose_leaf_splitter(world, 0.5f), only);
}

TEST(BspLeaf, ChooseSplitterReturnsNothingWhenEverythingIsUsed)
{
  std::vector<qt::Convex_polygon> world = qt::build_test_world();
  for (qt::Convex_polygon& polygon : world)
    polygon.used_as_splitter = true;
  EXPECT_EQ(choose_leaf_splitter(world, 0.5f), world.size());
  EXPECT_EQ(choose_leaf_splitter({}, 0.5f), 0u);
}
