#include "bsp_compile_leaf.h"
#include <bsp/query_leaf.h>
#include <view/viewer_glue.h>
#include <world/test.h>

#include <gtest/gtest.h>

#include <glm/glm.hpp>

namespace
{
qt::Bsp_leaf_tree test_leaves_() { return compile_bsp_leaf(qt::build_test_world()); }

bool standing_overlaps_(const qt::Bsp_leaf_tree& tree, const glm::vec3& eye)
{
  const qt::Aabb  standing = qt::view::player_standing_aabb(eye);
  const glm::vec3 center   = standing.center();
  glm::vec3       half     = standing.half_extent();
  half.x                   = qt::view::Player_body::camera_radius_m;
  half.y                   = qt::view::Player_body::camera_radius_m;
  return qt::bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(center, half));
}
} // namespace

TEST(ViewerGlueSlide, FreePoseStaysWhenTheCameraDoesNotMove)
{
  const qt::Bsp_leaf_tree leaves = test_leaves_();
  const glm::vec3         eye(3.0f, 3.0f, 1.70f);
  ASSERT_FALSE(standing_overlaps_(leaves, eye));

  const glm::vec3 stayed = qt::view::slide_move_solid(leaves, eye, eye, qt::view::Player_body::camera_radius_m);
  EXPECT_NEAR(stayed.x, eye.x, 1.0e-5f);
  EXPECT_NEAR(stayed.y, eye.y, 1.0e-5f);
  EXPECT_NEAR(stayed.z, eye.z, 1.0e-5f);
}

TEST(ViewerGlueSlide, FreePoseStopsBeforeAWall)
{
  const qt::Bsp_leaf_tree leaves = test_leaves_();
  const glm::vec3         from(5.50f, 1.0f, 1.70f);
  const glm::vec3         wanted(6.10f, 1.0f, 1.70f);
  ASSERT_FALSE(standing_overlaps_(leaves, from));

  const glm::vec3 stopped = qt::view::slide_move_solid(leaves, from, wanted, qt::view::Player_body::camera_radius_m);
  EXPECT_LT(stopped.x, wanted.x);
  EXPECT_FALSE(standing_overlaps_(leaves, stopped));
  EXPECT_LE(stopped.x + qt::view::Player_body::camera_radius_m, 6.0f + 1.0e-3f);
}

TEST(ViewerGlueSlide, FloorOverlapLiftsTheStandingBody)
{
  const qt::Bsp_leaf_tree leaves = test_leaves_();
  const glm::vec3         buried(3.0f, 3.0f, 0.80f);
  ASSERT_TRUE(standing_overlaps_(leaves, buried));

  const glm::vec3 lifted = qt::view::slide_move_solid(leaves, buried, buried, qt::view::Player_body::camera_radius_m);
  EXPECT_FALSE(standing_overlaps_(leaves, lifted));
  EXPECT_GT(lifted.z, buried.z);
  EXPECT_GE(lifted.z, qt::view::Player_body::player_below_eye_m - 1.0e-3f);

  const glm::vec3 walked = lifted + glm::vec3(0.20f, 0.0f, 0.0f);
  const glm::vec3 moved  = qt::view::slide_move_solid(leaves, lifted, walked, qt::view::Player_body::camera_radius_m);
  EXPECT_NEAR(moved.x, walked.x, 1.0e-4f);
  EXPECT_FALSE(standing_overlaps_(leaves, moved));
}

TEST(ViewerGlueSlide, WallOverlapShiftsTheStandingBodyIntoTheRoom)
{
  const qt::Bsp_leaf_tree leaves = test_leaves_();
  const glm::vec3         buried(5.90f, 1.0f, 1.70f);
  ASSERT_TRUE(standing_overlaps_(leaves, buried));

  const glm::vec3 freed = qt::view::slide_move_solid(leaves, buried, buried, qt::view::Player_body::camera_radius_m);
  EXPECT_FALSE(standing_overlaps_(leaves, freed));
  EXPECT_LT(freed.x, buried.x);

  const glm::vec3 walked = freed + glm::vec3(-0.20f, 0.0f, 0.0f);
  const glm::vec3 moved  = qt::view::slide_move_solid(leaves, freed, walked, qt::view::Player_body::camera_radius_m);
  EXPECT_NEAR(moved.x, walked.x, 1.0e-4f);
}

TEST(ViewerGlueSlide, DoorwayStaysOpenFromAFreePose)
{
  const qt::Bsp_leaf_tree leaves = test_leaves_();
  const glm::vec3         from(5.40f, 3.0f, 1.70f);
  const glm::vec3         wanted(6.80f, 3.0f, 1.70f);
  ASSERT_FALSE(standing_overlaps_(leaves, from));

  const glm::vec3 through = qt::view::slide_move_solid(leaves, from, wanted, qt::view::Player_body::camera_radius_m);
  EXPECT_NEAR(through.x, wanted.x, 1.0e-4f);
  EXPECT_FALSE(standing_overlaps_(leaves, through));
}
