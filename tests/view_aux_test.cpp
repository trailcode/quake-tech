#include <view/view_aux.h>

#include <gtest/gtest.h>

#include <cmath>

TEST(ViewAux, FollowPlayerPansWithThePlayerAndKeepsItInPlace)
{
  qt::View_aux aux;
  aux.reset_camera({glm::vec3(0.0f), glm::vec3(10.0f)});
  EXPECT_TRUE(aux.follow_player()); // on by default

  const glm::vec3 eye0 = aux.camera().position;
  aux.follow(glm::vec3(1.0f, 2.0f, 3.0f)); // first call only syncs
  EXPECT_EQ(aux.camera().position, eye0);

  aux.follow(glm::vec3(4.0f, 2.0f, 3.5f)); // player moved by (3, 0, 0.5)
  EXPECT_NEAR(aux.camera().position.x, eye0.x + 3.0f, 1.0e-5f);
  EXPECT_NEAR(aux.camera().position.y, eye0.y, 1.0e-5f);
  EXPECT_NEAR(aux.camera().position.z, eye0.z + 0.5f, 1.0e-5f);
}

TEST(ViewAux, FollowOffLeavesTheViewAloneAndResyncsOnToggle)
{
  qt::View_aux aux;
  aux.reset_camera({glm::vec3(0.0f), glm::vec3(10.0f)});
  aux.follow_player() = false;

  const glm::vec3 eye0 = aux.camera().position;
  aux.follow(glm::vec3(0.0f));
  aux.follow(glm::vec3(5.0f, 0.0f, 0.0f));
  EXPECT_EQ(aux.camera().position, eye0);

  // Turning it on later must not jump by the distance walked while it was off.
  aux.follow_player() = true;
  aux.follow(glm::vec3(5.0f, 0.0f, 0.0f));
  EXPECT_EQ(aux.camera().position, eye0);
  aux.follow(glm::vec3(6.0f, 0.0f, 0.0f));
  EXPECT_NEAR(aux.camera().position.x, eye0.x + 1.0f, 1.0e-5f);
}

TEST(ViewAux, ResetCameraResyncsFollowAfterARespawn)
{
  qt::View_aux aux;
  aux.reset_camera({glm::vec3(0.0f), glm::vec3(10.0f)});
  aux.follow(glm::vec3(0.0f));
  aux.reset_camera({glm::vec3(0.0f), glm::vec3(20.0f)}); // new world, player teleports
  const glm::vec3 eye = aux.camera().position;
  aux.follow(glm::vec3(100.0f, 100.0f, 0.0f));
  EXPECT_EQ(aux.camera().position, eye);
}

TEST(ViewAux, AutoClipKeepsWorldWhenZoomedOut)
{
  qt::View_aux        aux;
  const glm::vec3 lo(0.0f);
  const glm::vec3 hi(40.0f, 40.0f, 10.0f);
  aux.reset_camera({lo, hi});
  const glm::vec3 center = 0.5f * (lo + hi);
  aux.camera().zoom_toward(center, 40.0f);

  const glm::mat4 vp   = aux.view_proj();
  const glm::vec4 clip = vp * glm::vec4(center, 1.0f);
  ASSERT_GT(std::abs(clip.w), 1.0e-5f);
  const float ndc_z = clip.z / clip.w;
  EXPECT_GE(ndc_z, 0.0f);
  EXPECT_LE(ndc_z, 1.0f);

  const glm::vec4 corner = vp * glm::vec4(hi, 1.0f);
  ASSERT_GT(std::abs(corner.w), 1.0e-5f);
  const float cz = corner.z / corner.w;
  EXPECT_GE(cz, 0.0f);
  EXPECT_LE(cz, 1.0f);
}
