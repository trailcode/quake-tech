#include <bsp/pick.h> // lesson 04

#include <bsp/compile_node.h> // lesson 04
#include <bsp/query.h>        // lesson 04
#include <world/test.h>       // lesson 02

#include <gtest/gtest.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
glm::vec3 centroid_(const qt::Convex_poly& polygon)
{
  glm::vec3 sum(0.0f);
  for (const glm::vec3& v : polygon.vertices)
    sum += v;
  return sum / static_cast<float>(polygon.vertices.size());
}

// The same transform the viewer uses: right-handed look-at, perspective with a 0..1 depth range.
glm::mat4 view_proj_(const glm::vec3& eye, const glm::vec3& forward)
{
  const glm::mat4 view = glm::lookAtRH(eye, eye + forward, glm::vec3(0.0f, 0.0f, 1.0f));
  const glm::mat4 proj = glm::perspectiveRH_ZO(glm::radians(70.0f), 1.5f, 0.05f, 100.0f);
  return proj * view;
}
} // namespace

TEST(BspPick, ScreenCenterRayRunsAlongTheCameraForward)
{
  const glm::vec3        eye(1.0f, 2.0f, 1.5f);
  const glm::vec3        forward = glm::normalize(glm::vec3(1.0f, 0.5f, -0.1f));
  const qt::Bsp_pick_ray ray     = qt::bsp_screen_ray(view_proj_(eye, forward), 0.0f, 0.0f);

  EXPECT_NEAR(glm::length(ray.direction), 1.0f, 1e-4f);
  EXPECT_NEAR(glm::dot(ray.direction, forward), 1.0f, 1e-4f);
  // The origin is on the near plane, straight ahead of the eye.
  EXPECT_NEAR(glm::length(ray.origin - (eye + forward * 0.05f)), 0.0f, 1e-3f);
}

TEST(BspPick, ScreenEdgesTurnTheRayTheWayTheyShould)
{
  const glm::vec3 eye(0.0f, 0.0f, 1.5f);
  const glm::vec3 forward(1.0f, 0.0f, 0.0f); // yaw 0 looks along +X; +Y is to the left, +Z is up
  const glm::mat4 vp = view_proj_(eye, forward);

  const qt::Bsp_pick_ray left  = qt::bsp_screen_ray(vp, -1.0f, 0.0f);
  const qt::Bsp_pick_ray right = qt::bsp_screen_ray(vp, 1.0f, 0.0f);
  const qt::Bsp_pick_ray up    = qt::bsp_screen_ray(vp, 0.0f, 1.0f);
  EXPECT_GT(left.direction.y, 0.0f);
  EXPECT_LT(right.direction.y, 0.0f);
  EXPECT_GT(up.direction.z, 0.0f);
}

TEST(BspPick, EveryFaceIsPickedFromInFrontOfIt)
{
  const qt::Bsp_tree tree   = qt::compile_bsp_node(qt::build_test_world());
  const auto         owners = qt::bsp_polygon_owners(tree);
  ASSERT_EQ(owners.size(), tree.polygons.size());

  for (size_t i = 0; i < tree.polygons.size(); ++i)
  {
    const qt::Convex_poly& polygon = tree.polygons[i];
    const glm::vec3        normal  = polygon.normal();
    qt::Bsp_pick_ray       ray;
    ray.origin    = centroid_(polygon) + normal * 0.25f; // just in front of the face, in empty space
    ray.direction = -normal;

    const qt::Bsp_pick pick = qt::bsp_pick_polygon(tree, ray);
    EXPECT_EQ(pick.polygon, static_cast<int32_t>(i)) << "polygon " << i;
    EXPECT_EQ(pick.node, owners[i]) << "polygon " << i;
    EXPECT_NEAR(pick.distance_m, 0.25f, 1e-3f) << "polygon " << i;
  }
}

TEST(BspPick, AFaceSeenFromBehindIsNotPicked)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node(qt::build_test_world());
  for (size_t i = 0; i < tree.polygons.size(); ++i)
  {
    const qt::Convex_poly& polygon = tree.polygons[i];
    const glm::vec3        normal  = polygon.normal();
    qt::Bsp_pick_ray       ray;
    ray.origin    = centroid_(polygon) - normal * 0.25f; // behind the face, in solid space
    ray.direction = normal;                              // running away from it, through its back

    const qt::Bsp_pick pick = qt::bsp_pick_polygon(tree, ray);
    EXPECT_NE(pick.polygon, static_cast<int32_t>(i)) << "polygon " << i << " was picked through its back";
  }
}

TEST(BspPick, ARayThatLeavesTheWorldHitsNothing)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node(qt::build_test_world());
  qt::Bsp_pick_ray   ray;
  ray.origin    = glm::vec3(1000.0f, 0.0f, 0.0f);
  ray.direction = glm::vec3(1.0f, 0.0f, 0.0f);

  const qt::Bsp_pick pick = qt::bsp_pick_polygon(tree, ray);
  EXPECT_EQ(pick.polygon, -1);
  EXPECT_EQ(pick.node, -1);
}

TEST(BspPick, HitsFaceTheRayAndTheOwnerMatchesTheOwnerTable)
{
  const qt::Bsp_tree tree   = qt::compile_bsp_node(qt::build_test_world());
  const auto         owners = qt::bsp_polygon_owners(tree);

  // Rays from just inside the first polygon's room, fanned over a Fibonacci sphere.
  const glm::vec3 origin = centroid_(tree.polygons[0]) + tree.polygons[0].normal() * 0.5f;
  const int       count  = 400;
  int             hits   = 0;
  for (int k = 0; k < count; ++k)
  {
    const float      z     = 1.0f - 2.0f * (static_cast<float>(k) + 0.5f) / static_cast<float>(count);
    const float      r     = std::sqrt(1.0f - z * z);
    const float      angle = 2.399963f * static_cast<float>(k);
    qt::Bsp_pick_ray ray;
    ray.origin    = origin;
    ray.direction = glm::vec3(r * std::cos(angle), r * std::sin(angle), z);

    const qt::Bsp_pick pick = qt::bsp_pick_polygon(tree, ray);
    if (pick.polygon >= 0)
    {
      ++hits;
      const size_t index = static_cast<size_t>(pick.polygon);
      EXPECT_EQ(pick.node, owners[index]);
      EXPECT_LT(glm::dot(tree.polygons[index].normal(), ray.direction), 0.0f) << "ray " << k << " hit a back face";
      EXPECT_GT(pick.distance_m, 0.0f);
    }
  }
  // Inside a closed room most rays hit a wall.
  EXPECT_GT(hits, count / 2);
}
