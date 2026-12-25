#include "bsp_compile_leaf.h"
#include <bsp/query_leaf.h>
#include <geom/plane.h>
#include <geom/polygon.h>
#include <portal/ops.h>
#include "pvs_calc.h"
#include <pvs/encode_rle.h>
#include "render_overlay.h"
#include <world/test.h>

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <cmath>
#include <vector>

namespace
{
glm::vec3 leaf_centroid_(const qt::Bsp_leaf_tree& tree, uint32_t leaf)
{
  const qt::Bsp_leaf& info = tree.leaves[leaf];
  glm::vec3       sum(0.0f);
  size_t          n = 0;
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

size_t count_visible_pairs_(const qt::Pvs_set& pvs)
{
  size_t n = 0;
  for (uint32_t a = 0; a < pvs.leaf_count; ++a)
  {
    for (uint32_t b = 0; b < pvs.leaf_count; ++b)
    {
      if (qt::pvs_sees(pvs, a, b))
        ++n;
    }
  }
  return n;
}
} // namespace

TEST(Pvs, OneWayPortalsDoubleAndNormalsPointIntoNeighbor)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  const qt::Portal_set  set = qt::build_portals(tree, lo, hi);
  const Pvs_portals one = make_one_way_portals(set);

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

TEST(Pvs, ClipPortalPointsKeepsFrontHalf)
{
  std::vector<glm::vec3> quad = {glm::vec3(0, 0, 0), glm::vec3(2, 0, 0), glm::vec3(2, 0, 1), glm::vec3(0, 0, 1)};
  const qt::Plane            cut  = qt::plane_from_point_normal(glm::vec3(1, 0, 0), glm::vec3(1, 0, 0));
  ASSERT_TRUE(clip_portal_points(quad, cut, true));
  EXPECT_GE(quad.size(), 3u);
  for (const glm::vec3& p : quad)
    EXPECT_GE(cut.signed_distance(p), -1e-4f);

  std::vector<glm::vec3> behind = {glm::vec3(-2, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(-1, 0, 1), glm::vec3(-2, 0, 1)};
  EXPECT_FALSE(clip_portal_points(behind, cut, true));
  EXPECT_TRUE(behind.empty());
}

TEST(Pvs, ClipToAntiPenumbraDiscardsWhenEmpty)
{
  Portal_vis source = make_portal_vis_({glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)},
                                       glm::vec3(0, 1, 0), 0, 1);
  Portal_vis target = make_portal_vis_({glm::vec3(0, 2, 0), glm::vec3(1, 2, 0), glm::vec3(1, 2, 1), glm::vec3(0, 2, 1)},
                                       glm::vec3(0, 1, 0), 1, 2);
  const std::vector<qt::Plane> planes = build_anti_penumbra(source, target);
  ASSERT_FALSE(planes.empty());

  std::vector<glm::vec3> far_side = {glm::vec3(-10, 2, 0), glm::vec3(-9, 2, 0), glm::vec3(-9, 2, 1), glm::vec3(-10, 2, 1)};
  EXPECT_FALSE(clip_to_anti_penumbra(far_side, planes));

  std::vector<glm::vec3> aligned = target.points;
  EXPECT_TRUE(clip_to_anti_penumbra(aligned, planes));
  EXPECT_GE(aligned.size(), 3u);
}

TEST(Pvs, ClippedPvsIsSubsetOfPossibleAndSupersetOfSamples)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  const qt::Portal_set     set     = qt::build_portals(tree, lo, hi);
  Pvs_portals          portals = make_one_way_portals(set);
  const Pvs_calc_stats stats   = calculate_pvs(portals);
  EXPECT_FALSE(stats.cancelled);
  EXPECT_EQ(stats.portals_processed, portals.portals.size());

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

TEST(Pvs, ClippedPvsIsNotLargerThanFlood)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  const qt::Portal_set set = qt::build_portals(tree, lo, hi);

  Pvs_portals clipped = make_one_way_portals(set);
  calculate_pvs(clipped);
  const qt::Pvs_set clipped_pvs = pvs_from_portal_vis(clipped, tree.leaves.size());

  Pvs_portals flooded = make_one_way_portals(set);
  initial_portal_vis(flooded);
  flood_portal_vis_skeleton(flooded);
  const qt::Pvs_set flood_pvs = pvs_from_portal_vis(flooded, tree.leaves.size());

  const size_t clipped_n = count_visible_pairs_(clipped_pvs);
  const size_t flood_n   = count_visible_pairs_(flood_pvs);
  EXPECT_LE(clipped_n, flood_n);

  // Every clipped bit is allowed by the unclipped flood (clipping only rejects).
  for (uint32_t a = 0; a < tree.leaves.size(); ++a)
  {
    for (uint32_t b = 0; b < tree.leaves.size(); ++b)
    {
      if (qt::pvs_sees(clipped_pvs, a, b))
        EXPECT_TRUE(qt::pvs_sees(flood_pvs, a, b)) << "clipped must not invent pairs the flood missed";
    }
  }
}

TEST(Pvs, RealPvsDropsPairsVersusAllOnesOnFourRoomHub)
{
  // Opposite rooms are occluded; the placeholder marks every pair.
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  Pvs_portals portals = make_one_way_portals(qt::build_portals(tree, lo, hi));
  calculate_pvs(portals);
  const qt::Pvs_set clipped = pvs_from_portal_vis(portals, tree.leaves.size());
  const qt::Pvs_set all     = qt::pvs_placeholder_all_visible(tree.leaves.size());
  EXPECT_LT(count_visible_pairs_(clipped), count_visible_pairs_(all)) << "four-room hub PVS should drop pairs versus all-ones";
  for (uint32_t leaf = 0; leaf < clipped.leaf_count; ++leaf)
    EXPECT_TRUE(qt::pvs_sees(clipped, leaf, leaf));
}

TEST(Pvs, WriteLeafPvsRleRoundTripsAndCountsBytes)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  Pvs_portals portals = make_one_way_portals(qt::build_portals(tree, lo, hi));
  calculate_pvs(portals);

  const Pvs_leaf_output out = write_leaf_pvs(portals, tree.leaves.size());
  ASSERT_EQ(out.rle_offsets.size(), tree.leaves.size() + 1);
  EXPECT_EQ(out.rle_offsets.back(), out.rle.size());
  EXPECT_EQ(out.decoded.bits.size(), qt::pvs_row_bytes(tree.leaves.size()) * tree.leaves.size());

  const size_t stride = qt::pvs_row_bytes(tree.leaves.size());
  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    const size_t         begin = out.rle_offsets[leaf];
    const size_t         end   = out.rle_offsets[leaf + 1];
    std::vector<uint8_t> encoded(out.rle.begin() + static_cast<std::ptrdiff_t>(begin),
                                 out.rle.begin() + static_cast<std::ptrdiff_t>(end));
    std::vector<uint8_t> decoded;
    ASSERT_TRUE(qt::pvs_decode_rle(encoded, stride, decoded));
    for (size_t i = 0; i < stride; ++i)
      EXPECT_EQ(decoded[i], out.decoded.bits[leaf * stride + i]);
  }
}

TEST(Pvs, ProgressCallbackCanCancel)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  Pvs_portals portals = make_one_way_portals(qt::build_portals(tree, lo, hi));
  ASSERT_GT(portals.portals.size(), 1u);

  size_t               calls = 0;
  const Pvs_calc_stats stats = calculate_pvs(portals,
                                             [&](const Pvs_progress& p)
                                             {
                                               ++calls;
                                               EXPECT_LE(p.portals_done, p.portals_total);
                                               return p.portals_done < 1; // cancel after first portal
                                             });
  EXPECT_TRUE(stats.cancelled);
  EXPECT_EQ(stats.portals_processed, 1u);
  EXPECT_EQ(calls, 1u);
}

TEST(Pvs, AntiPenumbraEmptyWhenPortalsAreCoplanar)
{
  Portal_vis source    = make_portal_vis_({glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)},
                                          glm::vec3(0, 1, 0), 0, 1);
  Portal_vis target    = source;
  target.owner_leaf    = 1;
  target.neighbor_leaf = 2;
  EXPECT_TRUE(build_anti_penumbra(source, target).empty());
}

TEST(Pvs, SidePortalBeyondAPassageIsClippedAway)
{
  // Source and the first doorway are aligned. The next leaf has an aligned portal and one off to the side.
  // Separators from the source and the doorway must keep the aligned leaf and drop the side leaf.
  Pvs_portals portals;
  portals.portals.resize(3);
  portals.by_leaf.resize(5);

  Portal_vis& source   = portals.portals[0];
  source.points        = {glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)};
  source.plane         = qt::plane_from_point_normal(source.points[0], glm::vec3(0, 1, 0));
  source.owner_leaf    = 0;
  source.neighbor_leaf = 1;
  source.source_portal = 0;
  source.possible      = {0x1f};
  portals.by_leaf[0].push_back(0);

  Portal_vis& pass   = portals.portals[1];
  pass.points        = {glm::vec3(0, 2, 0), glm::vec3(1, 2, 0), glm::vec3(1, 2, 1), glm::vec3(0, 2, 1)};
  pass.plane         = qt::plane_from_point_normal(pass.points[0], glm::vec3(0, 1, 0));
  pass.owner_leaf    = 1;
  pass.neighbor_leaf = 2;
  pass.source_portal = 1;
  pass.possible      = {0x1f};
  portals.by_leaf[1].push_back(1);

  Portal_vis& aligned   = portals.portals[2];
  aligned.points        = {glm::vec3(0, 4, 0), glm::vec3(1, 4, 0), glm::vec3(1, 4, 1), glm::vec3(0, 4, 1)};
  aligned.plane         = qt::plane_from_point_normal(aligned.points[0], glm::vec3(0, 1, 0));
  aligned.owner_leaf    = 2;
  aligned.neighbor_leaf = 3;
  aligned.source_portal = 2;
  aligned.possible      = {0x1f};
  portals.by_leaf[2].push_back(2);

  Portal_vis side;
  side.points        = {glm::vec3(5, 4, 0), glm::vec3(6, 4, 0), glm::vec3(6, 4, 1), glm::vec3(5, 4, 1)};
  side.plane         = qt::plane_from_point_normal(side.points[0], glm::vec3(0, 1, 0));
  side.owner_leaf    = 2;
  side.neighbor_leaf = 4;
  side.source_portal = 3;
  side.possible      = {0x1f};
  portals.by_leaf[2].push_back(3);
  portals.portals.push_back(side);

  calc_portal_vis(portals, 0);
  EXPECT_TRUE(qt::pvs_get_bit(portals.portals[0].actual, 1));
  EXPECT_TRUE(qt::pvs_get_bit(portals.portals[0].actual, 2));
  EXPECT_TRUE(qt::pvs_get_bit(portals.portals[0].actual, 3));
  EXPECT_FALSE(qt::pvs_get_bit(portals.portals[0].actual, 4));
}

TEST(Pvs, CoplanarStackedPortalIsNotAPassage)
{
  // Two openings stacked in one plane. Looking through the upper opening must not walk through the lower one:
  // anti-penumbra builds no planes for that coplanar pair, and the lower leaf is not beyond the upper portal.
  Pvs_portals portals;
  portals.portals.resize(2);
  portals.by_leaf.resize(3);

  Portal_vis& upper   = portals.portals[0];
  upper.points        = {glm::vec3(0, 0, 1), glm::vec3(1, 0, 1), glm::vec3(1, 0, 2), glm::vec3(0, 0, 2)};
  upper.plane         = qt::plane_from_point_normal(upper.points[0], glm::vec3(0, 1, 0));
  upper.owner_leaf    = 0;
  upper.neighbor_leaf = 1;
  upper.source_portal = 0;
  upper.possible      = {0x07}; // leaves 0, 1, 2 so the coplanar neighbor is not filtered out early
  portals.by_leaf[0].push_back(0);

  Portal_vis& lower   = portals.portals[1];
  lower.points        = {glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1)};
  lower.plane         = qt::plane_from_point_normal(lower.points[0], glm::vec3(0, 1, 0));
  lower.owner_leaf    = 1;
  lower.neighbor_leaf = 2;
  lower.source_portal = 1;
  lower.possible      = {0x07};
  portals.by_leaf[1].push_back(1);

  calc_portal_vis(portals, 0);
  EXPECT_TRUE(qt::pvs_get_bit(portals.portals[0].actual, 1));
  EXPECT_FALSE(qt::pvs_get_bit(portals.portals[0].actual, 2));
}
