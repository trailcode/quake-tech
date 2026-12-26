#include "partition_view.h"

#include "geom/plane.h"

#include <geom/mesh.h> // lesson 02
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <cmath>

TEST(PartitionView, SplitPlaneOverlayLiesOnPlaneAndOvershootsTheWorldBox)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  glm::vec3                             lo;
  glm::vec3                             hi;
  polygon_bounds(world, lo, hi);

  Split_settings settings;
  const Plane    plane = split_plane(settings, world);
  const qt::Mesh mesh  = split_plane_overlay_mesh(plane, world, glm::vec3(0.20f, 0.95f, 0.28f));
  ASSERT_FALSE(mesh.edge_indices.empty());
  EXPECT_TRUE(mesh.triangle_indices.empty());

  glm::vec3 mesh_lo = mesh.vertices[0].position;
  glm::vec3 mesh_hi = mesh_lo;
  for (const qt::Vertex& v : mesh.vertices)
  {
    EXPECT_NEAR(plane.signed_distance(v.position), 0.0f, 1e-4f);
    mesh_lo = glm::min(mesh_lo, v.position);
    mesh_hi = glm::max(mesh_hi, v.position);
  }

  // Default split is x = 3. The patch covers 1.5 times the world box on Y and Z.
  const glm::vec3 center = 0.5f * (lo + hi);
  const glm::vec3 half   = 0.75f * (hi - lo);
  EXPECT_NEAR(mesh_lo.y, center.y - half.y, 1e-4f);
  EXPECT_NEAR(mesh_hi.y, center.y + half.y, 1e-4f);
  EXPECT_NEAR(mesh_lo.z, center.z - half.z, 1e-4f);
  EXPECT_NEAR(mesh_hi.z, center.z + half.z, 1e-4f);
  EXPECT_LT(mesh_lo.y, lo.y);
  EXPECT_GT(mesh_hi.y, hi.y);
  EXPECT_LT(mesh_lo.z, lo.z);
  EXPECT_GT(mesh_hi.z, hi.z);
}

TEST(PartitionView, SplitPlaneOverlayIsEmptyWhenThePlaneMissesTheExpandedBox)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  glm::vec3                             lo;
  glm::vec3                             hi;
  polygon_bounds(world, lo, hi);

  const Plane plane = plane_from_point_normal(hi + glm::vec3(20.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f));
  EXPECT_TRUE(split_plane_overlay_mesh(plane, world, glm::vec3(1.0f)).edge_indices.empty());
}

TEST(PartitionView, Tilt35MovesTheNormalOffEveryAxis)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  Split_settings                        settings;
  settings.plane       = c_split_plane_tilt_35;
  const Plane plane    = split_plane(settings, world);
  EXPECT_NEAR(glm::length(plane.normal), 1.0f, 1e-5f);
  EXPECT_GT(std::fabs(plane.normal.x), 0.1f);
  EXPECT_GT(std::fabs(plane.normal.y), 0.1f);
  EXPECT_GT(std::fabs(plane.normal.z), 0.1f);

  const qt::Mesh mesh = split_plane_overlay_mesh(plane, world, glm::vec3(0.20f, 0.95f, 0.28f));
  ASSERT_FALSE(mesh.edge_indices.empty());
  for (const qt::Vertex& v : mesh.vertices)
    EXPECT_NEAR(plane.signed_distance(v.position), 0.0f, 1e-4f);
}
