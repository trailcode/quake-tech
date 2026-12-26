#include <portal/ops.h> // lesson 07

#include "bsp_compile_leaf.h"
#include <bsp/query_leaf.h> // lesson 06
#include <geom/plane.h> // lesson 03
#include "render_overlay.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
// Every corner of the axis-aligned box, projected onto the plane, lies inside the square (or on its edge).
void expect_covers_box_(const qt::Convex_polygon& square, const qt::Plane& plane, const glm::vec3& lo, const glm::vec3& hi)
{
  for (int ix = 0; ix < 2; ++ix)
  {
    for (int iy = 0; iy < 2; ++iy)
    {
      for (int iz = 0; iz < 2; ++iz)
      {
        const glm::vec3 corner(ix ? hi.x : lo.x, iy ? hi.y : lo.y, iz ? hi.z : lo.z);
        const glm::vec3 foot = corner - plane.normal * plane.signed_distance(corner);
        EXPECT_TRUE(qt::polygon_contains_point(square, foot)) << "corner " << ix << iy << iz;
      }
    }
  }
}
} // namespace

TEST(Portals, LargeQuadLiesOnItsPlane)
{
  const qt::Plane     plane = qt::plane_from_point_normal(glm::vec3(3.0f, 3.0f, 1.5f), glm::vec3(0.0f, 1.0f, 0.0f));
  const glm::vec3 lo(0.0f, 0.0f, 0.0f);
  const glm::vec3 hi(12.0f, 6.0f, 3.0f);
  const qt::Convex_polygon square = qt::portal_large_quad(plane, {lo, hi});

  ASSERT_EQ(square.vertices.size(), 4u);
  for (const glm::vec3& v : square.vertices)
    EXPECT_NEAR(plane.signed_distance(v), 0.0f, 1e-4f);
}

TEST(Portals, LargeQuadNormalMatchesThePlane)
{
  // Oblique plane: the helper axis must not be parallel to the normal.
  const qt::Plane          plane  = qt::plane_from_point_normal(glm::vec3(6.0f, 3.0f, 1.5f), glm::vec3(0.3f, -0.5f, 0.8f));
  const qt::Convex_polygon square = qt::portal_large_quad(plane, {glm::vec3(0.0f), glm::vec3(12.0f, 6.0f, 3.0f)});
  EXPECT_GT(glm::dot(square.normal(), plane.normal), 0.99f);
}

TEST(Portals, LargeQuadCoversTheWorldBounds)
{
  const qt::Plane     plane = qt::plane_from_point_normal(glm::vec3(6.0f, 3.0f, 1.5f), glm::vec3(1.0f, 0.0f, 0.0f));
  const glm::vec3 lo(0.0f, 0.0f, 0.0f);
  const glm::vec3 hi(12.0f, 6.0f, 3.0f);
  expect_covers_box_(qt::portal_large_quad(plane, {lo, hi}), plane, lo, hi);
}

TEST(Portals, LargeQuadIsAQuarterPastTheWorldBounds)
{
  const qt::Plane          plane = qt::plane_from_point_normal(glm::vec3(6.0f, 3.0f, 1.5f), glm::vec3(0.0f, 1.0f, 0.0f));
  const glm::vec3          lo(0.0f, 0.0f, 0.0f);
  const glm::vec3          hi(12.0f, 6.0f, 3.0f);
  const qt::Aabb           world{lo, hi};
  const qt::Aabb           padded = qt::aabb_from_center_half(world.center(), 0.5f * 1.25f * world.extent());
  const qt::Convex_polygon square = qt::portal_large_quad(plane, world);
  const float              half   = 0.5f * glm::length(padded.extent());
  EXPECT_NEAR(square.area(), 4.0f * half * half, 1.0e-2f);
  expect_covers_box_(square, plane, padded.lo, padded.hi);
}

TEST(Portals, LargeQuadHandlesANormalAlongZ)
{
  // The helper switches to +X when the normal is nearly +Z, so this must not degenerate.
  const qt::Plane          plane  = qt::plane_from_point_normal(glm::vec3(6.0f, 3.0f, 1.5f), glm::vec3(0.0f, 0.0f, 1.0f));
  const qt::Convex_polygon square = qt::portal_large_quad(plane, {glm::vec3(0.0f), glm::vec3(12.0f, 6.0f, 3.0f)});
  ASSERT_EQ(square.vertices.size(), 4u);
  EXPECT_GT(square.area(), 1.0f);
  EXPECT_GT(glm::dot(square.normal(), plane.normal), 0.99f);
}

TEST(Portals, LeafFinderMatchesSolidClassificationAndLeafFaces)
{
  // The finder is iterative; this checks its answers against classify_point_solid and against each leaf's faces.
  // (A leaf's own faces alone do not define the leaf region: ancestor planes bound it too, so a face-only brute
  // force is not a correct oracle.)
  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(qt::build_test_world());
  const glm::vec3     samples[] = {
      glm::vec3(2.0f, 3.0f, 1.5f),  // room A
      glm::vec3(9.0f, 3.0f, 1.5f),  // room B
      glm::vec3(6.125f, 3.0f, 1.0f), // doorway tunnel
      glm::vec3(-1.0f, 3.0f, 1.5f), // outside: solid
      glm::vec3(5.0f, 5.0f, 5.0f),  // above the ceiling: solid
  };

  for (const glm::vec3& p : samples)
  {
    const int32_t found = qt::bsp_find_leaf(tree, p);
    const bool    solid = qt::classify_point_solid(tree, p);
    EXPECT_EQ(found < 0, solid) << "at (" << p.x << ", " << p.y << ", " << p.z << ")";
    if (found >= 0)
    {
      const qt::Bsp_leaf& info = tree.leaves[static_cast<size_t>(found)];
      for (uint32_t k = 0; k < info.polygon_count; ++k)
      {
        const qt::Plane face = qt::plane_from_polygon(tree.polygons[info.first_polygon + k]);
        EXPECT_GE(face.signed_distance(p), -1e-3f) << "leaf " << found << " face " << k;
      }
    }
  }
}

TEST(Portals, InitialPortalsOnePerLeafTreeNode)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;

  const std::vector<qt::Portal> portals = qt::build_initial_portals(tree, world_box);
  ASSERT_EQ(portals.size(), tree.nodes.size());
  for (size_t i = 0; i < portals.size(); ++i)
  {
    EXPECT_EQ(portals[i].node, static_cast<int32_t>(i));
    EXPECT_EQ(portals[i].plane.normal, tree.planes[tree.nodes[i].plane].normal);
    EXPECT_NEAR(portals[i].plane.distance, tree.planes[tree.nodes[i].plane].distance, 1e-6f);
    ASSERT_EQ(portals[i].polygon.vertices.size(), 4u);
    for (const glm::vec3& v : portals[i].polygon.vertices)
      EXPECT_NEAR(portals[i].plane.signed_distance(v), 0.0f, 1e-4f) << "portal " << i;
    expect_covers_box_(portals[i].polygon, portals[i].plane, lo, hi);
  }
}

TEST(Portals, PickPortalHitsFromEitherSide)
{
  const qt::Plane          plane = qt::plane_from_point_normal(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
  const qt::Convex_polygon quad  = qt::portal_large_quad(plane, {glm::vec3(-1.0f), glm::vec3(1.0f)});
  qt::Portal               portal;
  portal.polygon = quad;
  portal.plane   = plane;
  portal.node    = 0;
  const std::vector<qt::Portal> portals{portal};

  float   distance = -1.0f;
  int32_t hit      = qt::pick_portal(portals, glm::vec3(0.0f, -2.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), &distance);
  EXPECT_EQ(hit, 0);
  EXPECT_NEAR(distance, 2.0f, 1e-4f);

  distance = -1.0f;
  hit      = qt::pick_portal(portals, glm::vec3(0.0f, 2.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), &distance);
  EXPECT_EQ(hit, 0);
  EXPECT_NEAR(distance, 2.0f, 1e-4f);

  EXPECT_EQ(qt::pick_portal(portals, glm::vec3(0.0f, -2.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), nullptr), -1);
}

TEST(Portals, ClipPortalToPlaneKeepsTheChosenSide)
{
  qt::Convex_polygon square;
  square.vertices = {glm::vec3(-1.0f, 0.0f, -1.0f), glm::vec3(1.0f, 0.0f, -1.0f), glm::vec3(1.0f, 0.0f, 1.0f),
                     glm::vec3(-1.0f, 0.0f, 1.0f)};
  const qt::Plane cut = qt::plane_from_point_normal(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f));

  qt::Convex_polygon front = square;
  ASSERT_TRUE(qt::clip_portal_to_plane(cut, front, true));
  for (const glm::vec3& v : front.vertices)
    EXPECT_GE(cut.signed_distance(v), -1e-4f);

  qt::Convex_polygon back = square;
  ASSERT_TRUE(qt::clip_portal_to_plane(cut, back, false));
  for (const glm::vec3& v : back.vertices)
    EXPECT_LE(cut.signed_distance(v), 1e-4f);

  qt::Convex_polygon gone = square;
  const qt::Plane    miss = qt::plane_from_point_normal(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f));
  EXPECT_FALSE(qt::clip_portal_to_plane(miss, gone, true));
}

TEST(Portals, TwoRoomsOneDoorwayYieldsDoorSizedPortals)
{
  const std::vector<qt::Convex_polygon> world = qt::build_two_room_doorway_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  const qt::Aabb world_box = polygon_bounds(world);

  const qt::Portal_set set = qt::build_portals(tree, world_box);
  ASSERT_FALSE(set.portals.empty());
  EXPECT_EQ(set.by_leaf.size(), tree.leaves.size());
  EXPECT_GE(tree.leaves.size(), 2u);

  // Thick wall: empty meets empty only through the doorway, so every portal is door-sized (about 1 x 2.2),
  // not a full wall sheet. The doorway tunnel is usually its own leaf, so expect two portals (A-door, door-B).
  EXPECT_GE(set.portals.size(), 1u);
  EXPECT_LE(set.portals.size(), 3u);
  for (const qt::Portal& portal : set.portals)
  {
    EXPECT_NE(portal.leaf_a, portal.leaf_b);
    EXPECT_GE(portal.polygon.vertices.size(), 3u);
    EXPECT_GT(portal.polygon.area(), 0.5f);
    EXPECT_LT(portal.polygon.area(), 4.0f) << "portal must be doorway-sized, not a full wall";

    glm::vec3 mn = portal.polygon.vertices[0], mx = mn;
    for (const glm::vec3& v : portal.polygon.vertices)
    {
      mn = glm::min(mn, v);
      mx = glm::max(mx, v);
    }
    EXPECT_GE(mn.y, 2.5f - 1e-3f);
    EXPECT_LE(mx.y, 3.5f + 1e-3f);
    EXPECT_GE(mn.z, -1e-3f);
    EXPECT_LE(mx.z, 2.2f + 1e-3f);
  }
}

TEST(Portals, ClippedPortalsJoinTwoEmptyLeavesAndAreUnique)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  const qt::Aabb world_box = polygon_bounds(world);

  const qt::Portal_set set = qt::build_portals(tree, world_box);
  ASSERT_FALSE(set.portals.empty());
  ASSERT_EQ(set.by_leaf.size(), tree.leaves.size());

  for (size_t i = 0; i < set.portals.size(); ++i)
  {
    const qt::Portal& portal = set.portals[i];
    EXPECT_GE(portal.polygon.vertices.size(), 3u) << "portal " << i;
    EXPECT_GT(portal.polygon.area(), 1e-6f) << "portal " << i;
    ASSERT_GE(portal.leaf_a, 0) << "portal " << i;
    ASSERT_GE(portal.leaf_b, 0) << "portal " << i;
    EXPECT_NE(portal.leaf_a, portal.leaf_b) << "portal " << i;
    EXPECT_LT(static_cast<size_t>(portal.leaf_a), tree.leaves.size());
    EXPECT_LT(static_cast<size_t>(portal.leaf_b), tree.leaves.size());

    // A midpoint of the portal must classify as empty (on a leaf plane counts as front / empty).
    glm::vec3 mid(0.0f);
    for (const glm::vec3& v : portal.polygon.vertices)
      mid += v;
    mid /= static_cast<float>(portal.polygon.vertices.size());
    EXPECT_FALSE(qt::classify_point_solid(tree, mid)) << "portal " << i << " sits in solid";

    for (size_t j = i + 1; j < set.portals.size(); ++j)
    {
      const qt::Portal& other = set.portals[j];
      const bool same_pair =
          (portal.leaf_a == other.leaf_a && portal.leaf_b == other.leaf_b) ||
          (portal.leaf_a == other.leaf_b && portal.leaf_b == other.leaf_a);
      EXPECT_FALSE(same_pair) << "duplicate leaf pair at portals " << i << " and " << j;
    }
  }

  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
    EXPECT_GE(set.by_leaf[leaf].size(), 1u) << "leaf " << leaf << " has no portal";
}
