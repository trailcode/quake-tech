#include <cull/frustum.h> // lesson 10

#include <render/camera.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace
{
glm::mat4 look_down_x_(const glm::vec3& eye)
{
  qt::Camera cam;
  cam.position  = eye;
  cam.yaw_rad   = 0.0f; // +X
  cam.pitch_rad = 0.0f;
  cam.near_m    = 0.5f;
  cam.far_m     = 50.0f;
  cam.fov_y_deg = 90.0f;
  return cam.projection(1.0f) * cam.view();
}
} // namespace

TEST(Cull, PlanesAreNormalized)
{
  const auto planes = qt::frustum_planes(look_down_x_(glm::vec3(0.0f, 0.0f, 1.5f)));
  for (const qt::Plane& plane : planes)
    EXPECT_NEAR(glm::length(plane.normal), 1.0f, 1e-5f);
}

TEST(Cull, BoxInFrontOfCameraIsInside)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  // A small box a few meters along +X, around eye height.
  const glm::vec3 lo(2.0f, -0.25f, 1.25f);
  const glm::vec3 hi(2.5f, 0.25f, 1.75f);
  EXPECT_TRUE(qt::aabb_in_frustum({lo, hi}, planes));
}

TEST(Cull, BoxBehindCameraIsOutside)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  const glm::vec3 lo(-4.0f, -0.25f, 1.25f);
  const glm::vec3 hi(-3.5f, 0.25f, 1.75f);
  EXPECT_FALSE(qt::aabb_in_frustum({lo, hi}, planes));
}

TEST(Cull, NearPlaneUsesZeroToOneDepth)
{
  // Camera at origin looking -Z (GLM clip space). near = 1, so a point at z = -0.5 is in front of the
  // camera but closer than the near plane. WebGPU ZO extraction (row 2) rejects it; OpenGL's row3+row2
  // would keep it because that combination is the wrong near plane for 0..1 depth.
  const glm::mat4 view   = glm::lookAtRH(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
  const glm::mat4 proj   = glm::perspectiveRH_ZO(glm::radians(90.0f), 1.0f, 1.0f, 100.0f);
  const auto      planes = qt::frustum_planes(proj * view);

  const glm::vec3 between_cam_and_near(0.0f, 0.0f, -0.5f);
  EXPECT_TRUE(qt::aabb_behind_plane({between_cam_and_near, between_cam_and_near},
                                    planes[static_cast<size_t>(qt::Frustum_plane::Near)]));

  const glm::vec3 past_near(0.0f, 0.0f, -5.0f);
  EXPECT_FALSE(qt::aabb_behind_plane({past_near, past_near}, planes[static_cast<size_t>(qt::Frustum_plane::Near)]));
  EXPECT_TRUE(qt::aabb_in_frustum({past_near, past_near}, planes));
}

TEST(Cull, StraddlingBoxIsKept)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  // Crosses the camera (x = 0): half in front, half behind. Conservative keep.
  const glm::vec3 lo(-1.0f, -0.25f, 1.25f);
  const glm::vec3 hi(2.0f, 0.25f, 1.75f);
  EXPECT_TRUE(qt::aabb_in_frustum({lo, hi}, planes));
}

TEST(Cull, PolygonInFrontOfCameraMeetsFrustum)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  qt::Convex_poly poly;
  poly.vertices = {glm::vec3(3.0f, -0.5f, 1.0f), glm::vec3(3.0f, 0.5f, 1.0f), glm::vec3(3.0f, 0.5f, 2.0f),
                   glm::vec3(3.0f, -0.5f, 2.0f)};
  EXPECT_TRUE(qt::polygon_in_frustum(poly, planes));
}

TEST(Cull, PolygonCloserThanNearStillMeetsViewCone)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  // look_down_x_ uses near 0.5 m. A quad at x = 0.2 is in front of the eye and behind the near plane.
  qt::Convex_poly poly;
  poly.vertices = {glm::vec3(0.2f, -0.05f, 1.45f), glm::vec3(0.2f, 0.05f, 1.45f), glm::vec3(0.2f, 0.05f, 1.55f),
                   glm::vec3(0.2f, -0.05f, 1.55f)};
  EXPECT_TRUE(
      qt::aabb_behind_plane({poly.vertices[0], poly.vertices[0]}, planes[static_cast<size_t>(qt::Frustum_plane::Near)]));
  EXPECT_TRUE(qt::polygon_in_frustum(poly, planes));
}

TEST(Cull, PolygonBehindCameraMissesFrustum)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  qt::Convex_poly poly;
  poly.vertices = {glm::vec3(-3.0f, -0.5f, 1.0f), glm::vec3(-3.0f, 0.5f, 1.0f), glm::vec3(-3.0f, 0.5f, 2.0f),
                   glm::vec3(-3.0f, -0.5f, 2.0f)};
  EXPECT_FALSE(qt::polygon_in_frustum(poly, planes));
}

TEST(Cull, PolygonStraddlingSidePlaneIsKept)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const auto      planes = qt::frustum_planes(look_down_x_(eye));
  // Looking +X, 90 deg FOV, aspect 1: the side planes are y = +/- (x - near) roughly. A wide quad at x = 3
  // that sticks far past the right plane still meets the frustum.
  qt::Convex_poly poly;
  poly.vertices = {glm::vec3(3.0f, -8.0f, 1.0f), glm::vec3(3.0f, 8.0f, 1.0f), glm::vec3(3.0f, 8.0f, 2.0f),
                   glm::vec3(3.0f, -8.0f, 2.0f)};
  EXPECT_TRUE(qt::polygon_in_frustum(poly, planes));
}
