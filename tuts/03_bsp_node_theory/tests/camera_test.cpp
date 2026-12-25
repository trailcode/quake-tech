#include <render/camera.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

TEST(CameraFpv, BasisIsOrthonormalForManyAngles)
{
  qt::Camera cam;
  const float yaws[]   = {0.0f, 0.7f, 2.1f, -1.3f, glm::pi<float>()};
  const float pitches[] = {-1.2f, -0.3f, 0.0f, 0.5f, 1.4f};

  for (float yaw : yaws)
  {
    for (float pitch : pitches)
    {
      cam.yaw_rad   = yaw;
      cam.pitch_rad = pitch;
      const glm::vec3 f = cam.forward();
      const glm::vec3 r = cam.right();
      const glm::vec3 u = cam.up();

      EXPECT_NEAR(glm::length(f), 1.0f, 1e-5f);
      EXPECT_NEAR(glm::length(r), 1.0f, 1e-5f);
      EXPECT_NEAR(glm::length(u), 1.0f, 1e-5f);
      EXPECT_NEAR(glm::dot(f, r), 0.0f, 1e-5f);
      EXPECT_NEAR(glm::dot(f, u), 0.0f, 1e-5f);
      EXPECT_NEAR(glm::dot(r, u), 0.0f, 1e-5f);
      EXPECT_GT(u.z, 0.0f) << "up should stay on the +Z side for pitch in range";
    }
  }
}

TEST(CameraFpv, YawZeroLooksAlongPlusXWithRightAlongMinusY)
{
  qt::Camera cam;
  cam.yaw_rad   = 0.0f;
  cam.pitch_rad = 0.0f;
  EXPECT_NEAR(cam.forward().x, 1.0f, 1e-6f);
  EXPECT_NEAR(cam.right().y, -1.0f, 1e-6f);
  EXPECT_NEAR(cam.up().z, 1.0f, 1e-6f);
}

TEST(CameraFpv, PitchClampsAtEightyNineDegrees)
{
  qt::Camera cam;
  qt::Camera_input look_up;
  look_up.look_dy = -1.0e6f; // huge upward motion
  cam.update(0.016f, look_up);
  EXPECT_NEAR(glm::degrees(cam.pitch_rad), 89.0f, 1e-3f);

  qt::Camera_input look_down;
  look_down.look_dy = 1.0e6f;
  cam.update(0.016f, look_down);
  EXPECT_NEAR(glm::degrees(cam.pitch_rad), -89.0f, 1e-3f);
}

TEST(CameraFpv, ForwardMovementMatchesSpeedTimesDt)
{
  qt::Camera cam;
  cam.position      = glm::vec3(0.0f);
  cam.yaw_rad       = 0.0f;
  cam.pitch_rad     = 0.0f;
  cam.move_speed_mps = 6.0f;

  qt::Camera_input in;
  in.move_forward = 1.0f;
  cam.update(0.5f, in);
  EXPECT_NEAR(cam.position.x, 3.0f, 1e-5f);
  EXPECT_NEAR(cam.position.y, 0.0f, 1e-5f);
  EXPECT_NEAR(cam.position.z, 0.0f, 1e-5f);
}

TEST(CameraFpv, ShiftMultipliesSpeedByFour)
{
  qt::Camera cam;
  cam.position       = glm::vec3(0.0f);
  cam.move_speed_mps = 2.0f;

  qt::Camera_input in;
  in.move_forward = 1.0f;
  in.fast         = true;
  cam.update(1.0f, in);
  EXPECT_NEAR(cam.position.x, 8.0f, 1e-5f);
}

TEST(CameraFpv, MouseRightTurnsRight)
{
  qt::Camera cam;
  cam.yaw_rad   = 0.0f;
  cam.pitch_rad = 0.0f;
  const glm::vec3 old_right = cam.right();

  qt::Camera_input in;
  in.look_dx = 100.0f;
  cam.update(0.016f, in);

  // After turning right, the old right vector is closer to the new forward than before.
  EXPECT_GT(glm::dot(cam.forward(), old_right), 0.0f);
}

TEST(CameraFpv, RightArrowTurnsRightAtTheKeyRate)
{
  qt::Camera cam;
  cam.yaw_rad   = 0.0f;
  cam.pitch_rad = 0.0f;
  const glm::vec3 old_right = cam.right();

  qt::Camera_input in;
  in.turn_right = 1.0f;
  cam.update(0.5f, in); // 120 deg/s * 0.5 s = 60 degrees
  EXPECT_GT(glm::dot(cam.forward(), old_right), 0.0f);
  EXPECT_NEAR(glm::degrees(-cam.yaw_rad), 60.0f, 1e-3f);

  qt::Camera_input left;
  left.turn_right = -1.0f;
  cam.update(0.5f, left);
  EXPECT_NEAR(glm::degrees(cam.yaw_rad), 0.0f, 1e-3f);
}

TEST(CameraFpv, ShiftDoublesKeyboardTurnRate)
{
  qt::Camera cam;
  qt::Camera_input in;
  in.turn_right = 1.0f;
  in.fast       = true;
  cam.update(0.25f, in); // 120 * 2 * 0.25 = 60 degrees
  EXPECT_NEAR(glm::degrees(-cam.yaw_rad), 60.0f, 1e-3f);
}

TEST(CameraFpv, PageKeysTiltAndEndLevels)
{
  qt::Camera cam;
  qt::Camera_input up;
  up.look_up_key = 1.0f;
  cam.update(0.5f, up); // 90 deg/s * 0.5 s = 45 degrees
  EXPECT_NEAR(glm::degrees(cam.pitch_rad), 45.0f, 1e-3f);

  qt::Camera_input level;
  level.center_pitch = true;
  cam.update(0.016f, level);
  EXPECT_NEAR(cam.pitch_rad, 0.0f, 1e-6f);

  qt::Camera_input down;
  down.look_up_key = -1.0f;
  cam.update(10.0f, down); // far beyond the limit
  EXPECT_NEAR(glm::degrees(cam.pitch_rad), -89.0f, 1e-3f);
}

TEST(CameraFpv, ProjectionMapsNearToZeroAndFarToOne)
{
  // Depth range check: with GLM_FORCE_DEPTH_ZERO_TO_ONE and perspectiveRH_ZO, near maps to 0, far to 1.
  qt::Camera cam;
  const glm::mat4 p = cam.projection(16.0f / 9.0f);

  const glm::vec4 near_pt = p * glm::vec4(0.0f, 0.0f, -cam.near_m, 1.0f);
  const glm::vec4 far_pt  = p * glm::vec4(0.0f, 0.0f, -cam.far_m, 1.0f);
  EXPECT_NEAR(near_pt.z / near_pt.w, 0.0f, 1e-4f);
  EXPECT_NEAR(far_pt.z / far_pt.w, 1.0f, 1e-4f);
}

TEST(CameraFpv, OrbitKeepsDistanceAndLooksAtPivot)
{
  qt::Camera cam;
  cam.position  = glm::vec3(10.0f, 0.0f, 0.0f);
  cam.yaw_rad   = 0.0f;
  cam.pitch_rad = 0.0f;
  const glm::vec3 pivot(0.0f, 0.0f, 0.0f);
  cam.look_at(pivot);
  const float dist0 = glm::length(cam.position - pivot);

  cam.orbit_around(pivot, 200.0f, 0.0f);
  EXPECT_NEAR(glm::length(cam.position - pivot), dist0, 1e-4f);
  EXPECT_GT(glm::dot(cam.forward(), glm::normalize(pivot - cam.position)), 0.99f);
}

TEST(CameraFpv, OrbitAroundAnOffAxisPivotDoesNotRecenter)
{
  qt::Camera cam;
  cam.position = glm::vec3(8.0f, -6.0f, 4.5f);
  cam.look_at(glm::vec3(1.5f, 1.5f, 1.0f));
  const glm::vec3 pivot(1.5f, 1.5f, 0.0f);
  const float     aim0 = glm::dot(cam.forward(), glm::normalize(pivot - cam.position));

  cam.orbit_around(pivot, 0.0f, 0.0f);
  EXPECT_NEAR(cam.position.x, 8.0f, 1e-4f);
  EXPECT_NEAR(cam.position.y, -6.0f, 1e-4f);
  EXPECT_NEAR(cam.position.z, 4.5f, 1e-4f);

  cam.orbit_around(pivot, 40.0f, -15.0f);
  const float aim1 = glm::dot(cam.forward(), glm::normalize(pivot - cam.position));
  EXPECT_NEAR(aim1, aim0, 1e-3f);
}

TEST(CameraFpv, ZoomTowardScalesDistance)
{
  qt::Camera cam;
  cam.position = glm::vec3(0.0f, 0.0f, 10.0f);
  const glm::vec3 pivot(0.0f, 0.0f, 0.0f);
  cam.look_at(pivot);
  cam.zoom_toward(pivot, 0.5f);
  EXPECT_NEAR(glm::length(cam.position - pivot), 5.0f, 1e-4f);
}
