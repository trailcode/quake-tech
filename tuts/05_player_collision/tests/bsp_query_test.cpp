#include "bsp_compile_node.h"
#include "bsp_query.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

TEST(BspQuery, StandingBoxStopsAtWallsAndClearsTheDoorway)
{
  const Bsp_tree  tree = compile_bsp_node(qt::build_test_world());
  const glm::vec3 half(0.25f, 0.25f, 0.66f);

  EXPECT_FALSE(bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(glm::vec3(3.0f, 3.0f, 1.5f), half)));
  EXPECT_TRUE(bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(glm::vec3(5.90f, 1.0f, 1.5f), half)));
  EXPECT_FALSE(bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(glm::vec3(5.75f, 1.0f, 1.5f), half)));
  EXPECT_FALSE(bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(glm::vec3(6.10f, 3.0f, 1.0f), half)));
  EXPECT_TRUE(bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(glm::vec3(6.12f, 1.0f, 1.0f), glm::vec3(0.04f))));
}
