#include "bsp_compile_node.h"
#include "bsp_query.h"
#include "view_collide.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

namespace
{
Bsp_tree test_tree_() { return compile_bsp_node(qt::build_test_world()); }

bool standing_overlaps_(const Bsp_tree& tree, const glm::vec3& eye)
{
  const qt::Aabb  standing = player_standing_aabb(eye);
  const glm::vec3 center   = standing.center();
  glm::vec3       half     = standing.half_extent();
  half.x                   = Player_body::camera_radius_m;
  half.y                   = Player_body::camera_radius_m;
  return bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(center, half));
}
} // namespace

TEST(ViewCollide, FreePoseStaysWhenTheCameraDoesNotMove)
{
  const Bsp_tree  tree = test_tree_();
  const glm::vec3 eye(3.0f, 3.0f, 1.70f);
  ASSERT_FALSE(standing_overlaps_(tree, eye));

  const glm::vec3 stayed = slide_move_solid(tree, eye, eye, Player_body::camera_radius_m);
  EXPECT_NEAR(stayed.x, eye.x, 1.0e-5f);
  EXPECT_NEAR(stayed.y, eye.y, 1.0e-5f);
  EXPECT_NEAR(stayed.z, eye.z, 1.0e-5f);
}

TEST(ViewCollide, FreePoseStopsBeforeAWall)
{
  const Bsp_tree  tree = test_tree_();
  const glm::vec3 from(5.50f, 1.0f, 1.70f);
  const glm::vec3 wanted(6.10f, 1.0f, 1.70f);
  ASSERT_FALSE(standing_overlaps_(tree, from));

  const glm::vec3 stopped = slide_move_solid(tree, from, wanted, Player_body::camera_radius_m);
  EXPECT_LT(stopped.x, wanted.x);
  EXPECT_FALSE(standing_overlaps_(tree, stopped));
}

TEST(ViewCollide, FloorOverlapLiftsTheStandingBody)
{
  const Bsp_tree  tree = test_tree_();
  const glm::vec3 buried(3.0f, 3.0f, 0.80f);
  ASSERT_TRUE(standing_overlaps_(tree, buried));

  const glm::vec3 lifted = slide_move_solid(tree, buried, buried, Player_body::camera_radius_m);
  EXPECT_FALSE(standing_overlaps_(tree, lifted));
  EXPECT_GT(lifted.z, buried.z);

  const glm::vec3 walked = lifted + glm::vec3(0.20f, 0.0f, 0.0f);
  const glm::vec3 moved  = slide_move_solid(tree, lifted, walked, Player_body::camera_radius_m);
  EXPECT_NEAR(moved.x, walked.x, 1.0e-4f);
}

TEST(ViewCollide, WallOverlapShiftsTheStandingBodyIntoTheRoom)
{
  const Bsp_tree  tree = test_tree_();
  const glm::vec3 buried(5.90f, 1.0f, 1.70f);
  ASSERT_TRUE(standing_overlaps_(tree, buried));

  const glm::vec3 freed = slide_move_solid(tree, buried, buried, Player_body::camera_radius_m);
  EXPECT_FALSE(standing_overlaps_(tree, freed));
  EXPECT_LT(freed.x, buried.x);
}

TEST(ViewCollide, DoorwayStaysOpenFromAFreePose)
{
  const Bsp_tree  tree = test_tree_();
  const glm::vec3 from(5.40f, 3.0f, 1.70f);
  const glm::vec3 wanted(6.80f, 3.0f, 1.70f);
  ASSERT_FALSE(standing_overlaps_(tree, from));

  const glm::vec3 through = slide_move_solid(tree, from, wanted, Player_body::camera_radius_m);
  EXPECT_NEAR(through.x, wanted.x, 1.0e-4f);
  EXPECT_FALSE(standing_overlaps_(tree, through));
}
