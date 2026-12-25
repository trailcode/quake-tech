#include "bsp_compile_leaf.h"
#include <bsp/query_leaf.h> // lesson 06
#include <geom/plane.h> // lesson 03
#include <geom/polygon.h> // lesson 02
#include <portal/ops.h> // lesson 07
#include "pvs_calc.h"
#include <pvs/encode_rle.h> // lesson 05
#include "render_overlay.h"
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <cmath>
#include <vector>

namespace
{
glm::vec3 leaf_centroid_(const qt::Bsp_leaf_tree& tree, uint32_t leaf)
{
  const qt::Bsp_leaf& info = tree.leaves[leaf];
  glm::vec3            sum(0.0f);
  size_t               n = 0;
  for (uint32_t k = 0; k < info.polygon_count; ++k)
  {
    const qt::Convex_polygon& poly = tree.polygons[info.first_polygon + k];
    for (const glm::vec3& v : poly.vertices)
    {
      sum += v;
      ++n;
    }
  }
  if (n == 0)
    return glm::vec3(0.0f);

  return sum / static_cast<float>(n);
}

Portal_vis make_portal_vis_(std::vector<glm::vec3> pts, const glm::vec3& normal, int32_t owner, int32_t neighbor)
{
  Portal_vis p;
  p.points        = std::move(pts);
  p.plane         = qt::plane_from_point_normal(p.points[0], normal);
  p.owner_leaf    = owner;
  p.neighbor_leaf = neighbor;
  return p;
}
} // namespace

TEST(Pvs, OneWayPortalsDoubleAndNormalsPointIntoNeighbor)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  const qt::Portal_set  set  = qt::build_portals(tree, lo, hi);
  const Pvs_portals one  = make_one_way_portals(set);

  ASSERT_FALSE(set.portals.empty());
  EXPECT_EQ(one.portals.size(), set.portals.size() * 2);
  ASSERT_EQ(one.by_leaf.size(), tree.leaves.size());

  size_t owned = 0;
  for (const auto& list : one.by_leaf)
    owned += list.size();
  EXPECT_EQ(owned, one.portals.size());

  for (const Portal_vis& p : one.portals)
  {
    ASSERT_GE(p.owner_leaf, 0);
    ASSERT_GE(p.neighbor_leaf, 0);
    EXPECT_NE(p.owner_leaf, p.neighbor_leaf);
    EXPECT_GE(p.points.size(), 3u);

    const glm::vec3 neighbor_pt = leaf_centroid_(tree, static_cast<uint32_t>(p.neighbor_leaf));
    EXPECT_EQ(qt::classify_point(p.plane, neighbor_pt), qt::Side::Front)
        << "neighbor leaf center must lie in front of a one-way portal plane";
  }
}

TEST(Pvs, AntiPenumbraSeparatesAlignedDoorways)
{
  // Source in the Y=0 plane looking +Y; target parallel at Y=2. Hand check: separating side planes exist.
  Portal_vis source = make_portal_vis_({glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)},
                                       glm::vec3(0, 1, 0), 0, 1);
  Portal_vis target = make_portal_vis_({glm::vec3(0, 2, 0), glm::vec3(1, 2, 0), glm::vec3(1, 2, 1), glm::vec3(0, 2, 1)},
                                       glm::vec3(0, 1, 0), 1, 2);

  const std::vector<qt::Plane> planes = build_anti_penumbra(source, target);
  ASSERT_FALSE(planes.empty());

  for (const qt::Plane& pl : planes)
  {
    for (const glm::vec3& p : source.points)
      EXPECT_NE(qt::classify_point(pl, p), qt::Side::Front) << "source must not stick into the anti-penumbra front";
    bool target_front = false;
    for (const glm::vec3& p : target.points)
    {
      EXPECT_NE(qt::classify_point(pl, p), qt::Side::Back) << "target must not stick behind the plane";
      if (qt::classify_point(pl, p) == qt::Side::Front)
        target_front = true;
    }
    EXPECT_TRUE(target_front);
  }
}

TEST(Pvs, InitialVisRejectsPortalBehindPlane)
{
  Portal_vis a = make_portal_vis_({glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)},
                                  glm::vec3(0, 1, 0), 0, 1);
  // Entirely behind a's plane (negative Y).
  Portal_vis b = make_portal_vis_({glm::vec3(0, -2, 0), glm::vec3(1, -2, 0), glm::vec3(1, -2, 1), glm::vec3(0, -2, 1)},
                                  glm::vec3(0, -1, 0), 2, 3);

  Pvs_portals portals;
  portals.by_leaf.resize(4);
  portals.portals.push_back(a);
  portals.portals.push_back(b);
  portals.by_leaf[0].push_back(0);
  portals.by_leaf[2].push_back(1);
  for (Portal_vis& p : portals.portals)
  {
    p.possible.assign(qt::pvs_row_bytes(4), 0);
    p.actual.assign(qt::pvs_row_bytes(4), 0);
  }

  initial_portal_vis(portals);
  EXPECT_TRUE(qt::pvs_get_bit(portals.portals[0].possible, 1));  // always sees its neighbor
  EXPECT_FALSE(qt::pvs_get_bit(portals.portals[0].possible, 3)); // b's neighbor is behind
}

TEST(Pvs, FloodActualIsSubsetOfPossibleAndSupersetOfSamples)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  const qt::Portal_set  set     = qt::build_portals(tree, lo, hi);
  Pvs_portals       portals = make_one_way_portals(set);
  calculate_pvs(portals);

  const size_t leaf_count = tree.leaves.size();
  for (const Portal_vis& p : portals.portals)
  {
    for (size_t leaf = 0; leaf < leaf_count; ++leaf)
    {
      if (qt::pvs_get_bit(p.actual, leaf))
        EXPECT_TRUE(qt::pvs_get_bit(p.possible, leaf)) << "actual leaf must pass the possible filter";
    }
  }

  const qt::Pvs_set pvs = pvs_from_portal_vis(portals, leaf_count);

  // Brute-force samples: centroids of each leaf pair. If line of sight is clear, PVS must include the pair.
  for (uint32_t a = 0; a < leaf_count; ++a)
  {
    const glm::vec3 pa = leaf_centroid_(tree, a);
    EXPECT_TRUE(qt::pvs_sees(pvs, a, a));
    for (uint32_t b = 0; b < leaf_count; ++b)
    {
      if (a == b)
        continue;

      const glm::vec3 pb = leaf_centroid_(tree, b);
      if (!qt::line_of_sight_clear(tree, pa, pb))
        continue;

      EXPECT_TRUE(qt::pvs_sees(pvs, a, b)) << "leaf " << a << " should see " << b << " (centroid LOS)";
    }
  }
}

TEST(Pvs, AntiPenumbraEmptyWhenPortalsAreCoplanar)
{
  Portal_vis source = make_portal_vis_({glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)},
                                       glm::vec3(0, 1, 0), 0, 1);
  Portal_vis target = source;
  target.owner_leaf    = 1;
  target.neighbor_leaf = 2;
  EXPECT_TRUE(build_anti_penumbra(source, target).empty());
}
