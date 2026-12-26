#include "bsp_compile_leaf.h"
#include <bsp/compile_node.h>
#include <bsp/query.h>
#include <bsp/query_leaf.h>
#include <world/test.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace
{
const std::vector<float> c_weights = {0.0f, 0.5f, 2.0f};
constexpr uint32_t       c_seed    = 6u;

// Closed box with outward faces (same construction as bsp_compile_leaf_test).
std::vector<qt::Convex_polygon> make_box_(const glm::vec3& lo, const glm::vec3& hi)
{
  std::vector<qt::Convex_polygon> faces;
  for (int axis = 0; axis < 3; ++axis)
  {
    const int u = (axis + 1) % 3;
    const int v = (axis + 2) % 3;
    for (int side = 0; side < 2; ++side)
    {
      const float c      = (side == 1) ? hi[axis] : lo[axis];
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

glm::vec3 random_in_(std::mt19937& rng, const glm::vec3& lo, const glm::vec3& hi)
{
  std::uniform_real_distribution<float> u(0.0f, 1.0f);
  return lo + glm::vec3(u(rng), u(rng), u(rng)) * (hi - lo);
}

// One plane per polygon of the world (its wall or face).
std::vector<qt::Plane> face_planes_(const std::vector<qt::Convex_polygon>& polygons)
{
  std::vector<qt::Plane> planes;
  for (const qt::Convex_polygon& polygon : polygons)
    planes.push_back(qt::plane_from_polygon(polygon));
  return planes;
}

// True if `p` is within a millimetre of any of the planes.
bool near_any_plane_(const std::vector<qt::Plane>& planes, const glm::vec3& p)
{
  for (const qt::Plane& plane : planes)
  {
    if (std::fabs(plane.signed_distance(p)) < 1e-3f)
      return true;
  }
  return false;
}

qt::Bsp_leaf_tree leaf_tree_(const std::vector<qt::Convex_polygon>& polygons, float weight)
{
  Bsp_leaf_options options;
  options.balance_weight = weight;
  return compile_bsp_leaf(polygons, options);
}
} // namespace

TEST(BspLeafQuery, SolidAgreesWithNodeTreeOnRandomPoints)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Bsp_tree                    nodes = qt::compile_bsp_node(world);
  std::mt19937                      rng(c_seed);
  for (float weight : c_weights)
  {
    const qt::Bsp_leaf_tree leaves = leaf_tree_(world, weight);
    int                 mismatches = 0;
    glm::vec3           first_bad{0.0f};
    for (int i = 0; i < 2000; ++i)
      if (const glm::vec3 p = random_in_(rng, glm::vec3(-1.0f, -1.0f, -1.0f), glm::vec3(13.0f, 7.0f, 4.0f));
          qt::classify_point_solid(leaves, p) != qt::classify_point_solid(nodes, p))
      {
        if (mismatches == 0)
          first_bad = p;
        ++mismatches;
      }

    EXPECT_EQ(mismatches, 0) << "weight " << weight << ", first mismatch at (" << first_bad.x << ", " << first_bad.y
                             << ", " << first_bad.z << ")";
  }
}

TEST(BspLeafQuery, FoundLeafContainsThePoint)
{
  // The leaf a point lands in must have it in front of (or on) every one of its polygons. -1 means solid.
  const std::vector<qt::Convex_polygon> world  = qt::build_test_world();
  const qt::Bsp_leaf_tree               leaves = leaf_tree_(world, 0.5f);
  std::mt19937                      rng(c_seed + 1);
  int                               empty_hits = 0;
  for (int i = 0; i < 2000; ++i)
  {
    const glm::vec3 p     = random_in_(rng, glm::vec3(-1.0f, -1.0f, -1.0f), glm::vec3(13.0f, 7.0f, 4.0f));
    const int32_t   leaf  = qt::bsp_find_leaf(leaves, p);
    const bool      solid = qt::classify_point_solid(leaves, p);
    EXPECT_EQ(leaf < 0, solid);
    if (leaf >= 0)
    {
      ++empty_hits;
      ASSERT_LT(static_cast<size_t>(leaf), leaves.leaves.size());
      const qt::Bsp_leaf& info = leaves.leaves[static_cast<size_t>(leaf)];
      for (uint32_t k = 0; k < info.polygon_count; ++k)
      {
        const qt::Plane face = qt::plane_from_polygon(leaves.polygons[info.first_polygon + k]);
        EXPECT_GE(face.signed_distance(p), -1e-3f);
      }
    }
  }
  EXPECT_GT(empty_hits, 0);
}

TEST(BspLeafQuery, LineOfSightAgreesWithNodeTreeOnRandomSegments)
{
  const std::vector<qt::Convex_polygon> world       = qt::build_test_world();
  const qt::Bsp_tree                    nodes       = qt::compile_bsp_node(world);
  const std::vector<qt::Plane>          wall_planes = face_planes_(world);
  std::mt19937                      rng(c_seed + 2);
  for (float weight : c_weights)
  {
    const qt::Bsp_leaf_tree leaves = leaf_tree_(world, weight);
    int                 mismatches = 0;
    int                 blocked    = 0;
    int                 compared   = 0;
    std::string         first_bad;
    for (int i = 0; i < 3000; ++i)
    {
      const glm::vec3 a = random_in_(rng, glm::vec3(0.2f, 0.2f, 0.2f), glm::vec3(11.8f, 5.8f, 2.8f));
      const glm::vec3 b = random_in_(rng, glm::vec3(0.2f, 0.2f, 0.2f), glm::vec3(11.8f, 5.8f, 2.8f));
      // An endpoint lying on a wall is a degenerate call: the node tree treats it as the front side, the leaf tree
      // sees it touch the wall. Both answers are defensible there, so such samples are skipped, not compared.
      const bool degenerate = near_any_plane_(wall_planes, a) || near_any_plane_(wall_planes, b);
      if (degenerate)
        continue;

      ++compared;
      const bool leaf_clear = qt::line_of_sight_clear(leaves, a, b);
      const bool node_clear = qt::line_of_sight_clear(nodes, a, b);
      if (!leaf_clear)
        ++blocked;

      if (leaf_clear != node_clear)
      {
        if (mismatches == 0)
        {
          first_bad = "a=(" + std::to_string(a.x) + "," + std::to_string(a.y) + "," + std::to_string(a.z) + ") b=(" +
                      std::to_string(b.x) + "," + std::to_string(b.y) + "," + std::to_string(b.z) + ") leaf_clear=" +
                      std::to_string(leaf_clear) + " node_clear=" + std::to_string(node_clear);
        }
        ++mismatches;
      }
    }
    EXPECT_EQ(mismatches, 0) << "weight " << weight << ", first: " << first_bad;
    EXPECT_GT(compared, 2500);
    EXPECT_GT(blocked, 0); // the sample must include blocked sight lines, or the test proves nothing
  }
}

TEST(BspLeafQuery, WallsDoorwayAndXWallsBlockSightAsExpected)
{
  const std::vector<qt::Convex_polygon> world  = qt::build_test_world();
  const qt::Bsp_leaf_tree               leaves = leaf_tree_(world, 0.5f);

  // Through the solid part of the shared wall (y = 1 is below the doorway): blocked.
  EXPECT_FALSE(qt::line_of_sight_clear(leaves, glm::vec3(3.0f, 1.0f, 1.0f), glm::vec3(9.0f, 1.0f, 1.0f)));
  // Through the doorway (y 2.5..3.5, z up to 2.2) at y = 3, z = 1: clear.
  EXPECT_TRUE(qt::line_of_sight_clear(leaves, glm::vec3(3.0f, 3.0f, 1.0f), glm::vec3(9.0f, 3.0f, 1.0f)));
  // Through a solid pillar in room B: blocked.
  {
    const qt::Test_pillar& p0 = qt::c_test_pillars[0];
    const glm::vec3    ex(std::cos(p0.yaw_rad), std::sin(p0.yaw_rad), 0.0f);
    EXPECT_FALSE(qt::line_of_sight_clear(leaves, p0.center - 1.2f * ex, p0.center + 1.2f * ex));
  }
  // Inside one room, away from every wall: clear.
  EXPECT_TRUE(qt::line_of_sight_clear(leaves, glm::vec3(1.0f, 1.0f, 1.0f), glm::vec3(4.0f, 4.0f, 1.5f)));
}

TEST(BspLeafQuery, ClosedBoxInteriorIsSolidAndOutsideIsEmpty)
{
  const std::vector<qt::Convex_polygon> box    = make_box_(glm::vec3(0.0f), glm::vec3(2.0f, 3.0f, 4.0f));
  const qt::Bsp_leaf_tree               leaves = leaf_tree_(box, 0.5f);

  EXPECT_TRUE(qt::classify_point_solid(leaves, glm::vec3(1.0f, 1.5f, 2.0f)));
  EXPECT_FALSE(qt::classify_point_solid(leaves, glm::vec3(5.0f, 5.0f, 5.0f)));
  EXPECT_EQ(qt::bsp_find_leaf(leaves, glm::vec3(1.0f, 1.5f, 2.0f)), -1);
  EXPECT_GE(qt::bsp_find_leaf(leaves, glm::vec3(5.0f, 5.0f, 5.0f)), 0);

  // A sight line through the box is blocked; one that passes beside it is clear.
  EXPECT_FALSE(qt::line_of_sight_clear(leaves, glm::vec3(-1.0f, 1.5f, 2.0f), glm::vec3(3.0f, 1.5f, 2.0f)));
  EXPECT_TRUE(qt::line_of_sight_clear(leaves, glm::vec3(-1.0f, -1.0f, 2.0f), glm::vec3(3.0f, -1.0f, 2.0f)));
}

TEST(BspLeafQuery, StandingBoxStopsAtWallsAndClearsTheDoorway)
{
  const std::vector<qt::Convex_polygon> world  = qt::build_test_world();
  const qt::Bsp_leaf_tree               leaves = leaf_tree_(world, 0.5f);
  const glm::vec3                   half(0.25f, 0.25f, 0.66f);

  // Room A, well clear of the shared wall at x = 6.
  const glm::vec3 open(3.0f, 3.0f, 1.5f);
  EXPECT_FALSE(qt::bsp_aabb_overlaps_solid(leaves, qt::aabb_from_center_half(open, half)));

  // The box crosses the solid part of the shared wall (y = 1 is below the doorway).
  const glm::vec3 in_wall(5.90f, 1.0f, 1.5f);
  EXPECT_TRUE(qt::bsp_aabb_overlaps_solid(leaves, qt::aabb_from_center_half(in_wall, half)));

  // Touching the wall face is not an overlap.
  const glm::vec3 touch(5.75f, 1.0f, 1.5f);
  EXPECT_FALSE(qt::bsp_aabb_overlaps_solid(leaves, qt::aabb_from_center_half(touch, half)));

  // Through the doorway tunnel the same box stays in empty space.
  const glm::vec3 door(6.10f, 3.0f, 1.0f);
  EXPECT_FALSE(qt::bsp_aabb_overlaps_solid(leaves, qt::aabb_from_center_half(door, half)));

  // Entirely inside the solid wall slab: the center is solid even though no face cuts the box.
  const glm::vec3 buried(6.12f, 1.0f, 1.0f);
  const glm::vec3 small(0.04f, 0.04f, 0.04f);
  EXPECT_TRUE(qt::bsp_aabb_overlaps_solid(leaves, qt::aabb_from_center_half(buried, small)));
}
