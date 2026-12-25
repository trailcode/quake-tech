#include <bsp/compile_node.h> // lesson 04
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace
{
// Quad from p0 along u then v; its normal is normalize(cross(u, v)).
qt::Convex_polygon quad_(const glm::vec3& p0, const glm::vec3& u, const glm::vec3& v)
{
  qt::Convex_polygon polygon;
  polygon.vertices = {p0, p0 + u, p0 + u + v, p0 + v};
  return polygon;
}

float total_area_(const std::vector<qt::Convex_polygon>& polygons)
{
  float sum = 0.0f;
  for (const qt::Convex_polygon& polygon : polygons)
    sum += polygon.area();
  return sum;
}
} // namespace

TEST(BspCompileNode, ScoreIsSplitsPlusWeightedImbalance)
{
  EXPECT_FLOAT_EQ(qt::score_splitter(0, 5, 5, 1.0f), 0.0f);
  EXPECT_FLOAT_EQ(qt::score_splitter(2, 7, 3, 0.5f), 2.0f + 0.5f * 4.0f);
  EXPECT_FLOAT_EQ(qt::score_splitter(2, 3, 7, 0.5f), 2.0f + 0.5f * 4.0f) << "imbalance must not depend on which side is bigger";
  EXPECT_FLOAT_EQ(qt::score_splitter(3, 1, 9, 0.0f), 3.0f) << "weight 0 looks at splits only";
}

TEST(BspCompileNode, NoPolygonsGivesAnEmptyTree)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node({});
  EXPECT_TRUE(tree.nodes.empty());
  EXPECT_EQ(tree.root, qt::c_child_empty);
  std::string error;
  EXPECT_TRUE(qt::validate_bsp(tree, error)) << error;
}

TEST(BspCompileNode, OnePolygonIsOneNodeWithEmptyFrontAndSolidBack)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node({quad_({0, 0, 0}, {4, 0, 0}, {0, 4, 0})}); // normal +Z
  ASSERT_EQ(tree.nodes.size(), 1u);
  EXPECT_EQ(tree.root, 0);
  EXPECT_EQ(tree.nodes[0].front, qt::c_child_empty);
  EXPECT_EQ(tree.nodes[0].back, qt::c_child_solid);
  EXPECT_EQ(tree.nodes[0].polygon_count, 1u);
  EXPECT_EQ(tree.stats.max_depth, 1u);
  EXPECT_EQ(tree.stats.empty_terminators, 1u);
  EXPECT_EQ(tree.stats.solid_terminators, 1u);
  std::string error;
  EXPECT_TRUE(qt::validate_bsp(tree, error)) << error;
}

TEST(BspCompileNode, CoplanarSameFacingPolygonsShareOneNode)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node({quad_({0, 0, 0}, {1, 0, 0}, {0, 1, 0}), quad_({3, 0, 0}, {1, 0, 0}, {0, 1, 0})});
  ASSERT_EQ(tree.nodes.size(), 1u);
  EXPECT_EQ(tree.nodes[0].polygon_count, 2u);
}

TEST(BspCompileNode, CoplanarOppositeFacingPolygonGoesBehind)
{
  // Same footprint, opposite normals: the way two rooms share a thin wall.
  const qt::Convex_polygon up   = quad_({0, 0, 0}, {2, 0, 0}, {0, 2, 0}); // +Z
  const qt::Convex_polygon down = quad_({0, 0, 0}, {0, 2, 0}, {2, 0, 0}); // -Z
  const qt::Bsp_tree       tree = qt::compile_bsp_node({up, down});

  ASSERT_EQ(tree.nodes.size(), 2u);
  EXPECT_EQ(tree.nodes[0].polygon_count, 1u);
  EXPECT_GE(tree.nodes[0].back, 0) << "the opposite polygon becomes the back child";
  EXPECT_EQ(tree.nodes[0].front, qt::c_child_empty);
  std::string error;
  EXPECT_TRUE(qt::validate_bsp(tree, error)) << error;
}

TEST(BspCompileNode, SpanningPolygonIsSplitAndCounted)
{
  // A tall wall crossing the plane of a floor-like quad: one cut.
  const qt::Convex_polygon floor = quad_({-2, -2, 0}, {4, 0, 0}, {0, 4, 0});   // +Z at z = 0
  const qt::Convex_polygon wall  = quad_({0, -1, -1}, {0, 2, 0}, {0, 0, 2});   // x = 0, spans z -1..1
  qt::Bsp_options          options;
  options.balance_weight = 0.0f;
  const qt::Bsp_tree tree = qt::compile_bsp_node({floor, wall}, options);

  std::string error;
  EXPECT_TRUE(qt::validate_bsp(tree, error)) << error;
  EXPECT_EQ(tree.stats.polygons_in, 2u);
  EXPECT_EQ(tree.stats.split_count, 1u);
  EXPECT_EQ(tree.stats.polygons_out, 3u);
  EXPECT_NEAR(total_area_(tree.polygons), floor.area() + wall.area(), 1e-4f);
}

TEST(BspCompileNode, TestWorldTreeIsValidForEveryBalanceWeight)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const float                       input_area = total_area_(world);

  for (float weight : {0.0f, 0.25f, 0.5f, 1.0f, 4.0f})
  {
    qt::Bsp_options options;
    options.balance_weight = weight;
    const qt::Bsp_tree tree    = qt::compile_bsp_node(world, options);

    std::string error;
    EXPECT_TRUE(qt::validate_bsp(tree, error)) << "weight " << weight << ": " << error;
    EXPECT_EQ(tree.stats.polygons_in, world.size());
    EXPECT_EQ(tree.stats.polygons_out, world.size() + tree.stats.split_count) << "every cut adds exactly one polygon";
    EXPECT_NEAR(total_area_(tree.polygons), input_area, 1e-3f) << "splitting must not change the total area";
    EXPECT_GE(tree.stats.node_count, 1u);
    EXPECT_LE(tree.stats.max_depth, tree.stats.node_count);
  }
  // Yawed pillars make non-zero splits the usual case; weight 0 can still dodge cuts by ordering.
  {
    qt::Bsp_options options;
    options.balance_weight = 0.5f;
    const qt::Bsp_tree tree    = qt::compile_bsp_node(world, options);
    EXPECT_GE(tree.stats.split_count, 1u) << "angled pillars cut room faces at weight 0.5";
  }
}

TEST(BspCompileNode, TestWorldStatsTrendWithBalanceWeight)
{
  // More balance weight -> shallower or equal depth and at least as many splits.
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  size_t                            prev_depth  = 100000;
  size_t                            prev_splits = 0;
  for (float weight : {0.0f, 0.5f, 1.0f, 4.0f})
  {
    qt::Bsp_options options;
    options.balance_weight = weight;
    const qt::Bsp_tree tree    = qt::compile_bsp_node(world, options);
    EXPECT_LE(tree.stats.max_depth, prev_depth) << "weight " << weight;
    EXPECT_GE(tree.stats.split_count, prev_splits) << "weight " << weight;
    prev_depth  = tree.stats.max_depth;
    prev_splits = tree.stats.split_count;
  }
  EXPECT_GE(prev_splits, 1u);
}

TEST(BspCompileNode, ChildLinksAccountForEveryTerminator)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node(qt::build_test_world());
  // A tree with N nodes has 2N child links; N - 1 of them point at nodes, the rest are terminators.
  EXPECT_EQ(tree.stats.empty_terminators + tree.stats.solid_terminators, tree.stats.node_count + 1);
}

TEST(BspCompileNode, RandomPolygonSoupBuildsAndValidates)
{
  std::mt19937                          rng(12345);
  std::uniform_real_distribution<float> coord(0.0f, 10.0f);
  auto                                  point = [&]() { return glm::vec3(coord(rng), coord(rng), coord(rng)); };

  std::vector<qt::Convex_polygon> soup;
  while (soup.size() < 40)
  {
    qt::Convex_polygon triangle;
    triangle.vertices = {point(), point(), point()};
    // A random triangle can be nearly degenerate; keep only ones with a safe area and a sane shape.
    const glm::vec3 cross = glm::cross(triangle.vertices[1] - triangle.vertices[0], triangle.vertices[2] - triangle.vertices[0]);
    if (glm::length(cross) > 2.0f)
      soup.push_back(triangle);
  }
  const float input_area = total_area_(soup);

  for (float weight : {0.0f, 0.5f, 2.0f})
  {
    qt::Bsp_options options;
    options.balance_weight = weight;
    const qt::Bsp_tree tree    = qt::compile_bsp_node(soup, options);

    std::string error;
    EXPECT_TRUE(qt::validate_bsp(tree, error)) << "weight " << weight << ": " << error;
    EXPECT_NEAR(total_area_(tree.polygons), input_area, input_area * 1e-3f);
    EXPECT_EQ(tree.stats.polygons_out, soup.size() + tree.stats.split_count);
  }
}
