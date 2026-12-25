#include "bsp_compile_leaf.h"
#include <bsp/query.h>
#include <bsp/query_leaf.h>
#include <csg/bool.h>
#include "csg_brush.h"
#include "csg_clip.h"
#include <csg/clip2d.h>
#include "csg_clip_convex.h"
#include "csg_fixture.h"
#include "csg_shape.h"
#include "csg_world.h"
#include <portal/ops.h>
#include "pvs_calc.h"
#include "render_overlay.h"
#include <world/io.h>
#include "world_validate.h"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

namespace
{
constexpr float c_probe_m = 0.05f;
constexpr int   c_grid    = 64;

glm::vec3 centroid_(const qt::Convex_polygon& poly)
{
  glm::vec3 c(0.0f);
  for (const glm::vec3& v : poly.vertices)
    c += v;
  return c / static_cast<float>(poly.vertices.size());
}

bool result_solid_(const Csg_box& a, const Csg_box& b, qt::Csg_op op, const glm::vec3& p)
{
  return qt::csg_solid(op, csg_point_in_box(a, p), csg_point_in_box(b, p));
}

float sampled_volume_(const Csg_box& a, const Csg_box& b, qt::Csg_op op)
{
  const glm::vec3 lo = glm::min(a.min, b.min);
  const glm::vec3 hi = glm::max(a.max, b.max);
  const glm::vec3 d  = hi - lo;
  const float     cell =
      (d.x / static_cast<float>(c_grid)) * (d.y / static_cast<float>(c_grid)) * (d.z / static_cast<float>(c_grid));
  int hits = 0;
  for (int iz = 0; iz < c_grid; ++iz)
  {
    for (int iy = 0; iy < c_grid; ++iy)
    {
      for (int ix = 0; ix < c_grid; ++ix)
        if (const glm::vec3 p = lo + glm::vec3((static_cast<float>(ix) + 0.5f) * d.x / static_cast<float>(c_grid),
                                               (static_cast<float>(iy) + 0.5f) * d.y / static_cast<float>(c_grid),
                                               (static_cast<float>(iz) + 0.5f) * d.z / static_cast<float>(c_grid));
            result_solid_(a, b, op, p))
          ++hits;
    }
  }
  return static_cast<float>(hits) * cell;
}

void expect_fragments_bound_result_(const Csg_box& a, const Csg_box& b, qt::Csg_op op)
{
  const std::vector<Csg_fragment> frags = csg_fixture_fragments(a, b, op);
  for (const Csg_fragment& frag : frags)
  {
    ASSERT_GE(frag.polygon.vertices.size(), 3u);
    const glm::vec3 n     = frag.polygon.normal();
    const glm::vec3 c     = centroid_(frag.polygon);
    const glm::vec3 front = c + c_probe_m * n;
    const glm::vec3 back  = c - c_probe_m * n;
    EXPECT_FALSE(result_solid_(a, b, op, front)) << "front should be empty";
    EXPECT_TRUE(result_solid_(a, b, op, back)) << "back should be solid";
  }
}

void expect_pair_(const Csg_box& a, const Csg_box& b, qt::Csg_op op, float expect_area)
{
  const std::vector<Csg_fragment> frags = csg_fixture_fragments(a, b, op);
  const float                     vol   = csg_result_volume(a, b, op);
  EXPECT_NEAR(csg_fragments_volume(frags), vol, 1e-4f);
  EXPECT_NEAR(csg_fragments_area(frags), expect_area, 1e-4f);
  EXPECT_NEAR(sampled_volume_(a, b, op), vol, 0.35f);
  expect_fragments_bound_result_(a, b, op);
}
} // namespace

TEST(Csg, TruthTablesMatchSolidEmpty)
{
  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Union, false, false));
  EXPECT_TRUE(qt::csg_solid(qt::Csg_op::Union, false, true));
  EXPECT_TRUE(qt::csg_solid(qt::Csg_op::Union, true, false));
  EXPECT_TRUE(qt::csg_solid(qt::Csg_op::Union, true, true));

  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Intersection, false, false));
  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Intersection, false, true));
  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Intersection, true, false));
  EXPECT_TRUE(qt::csg_solid(qt::Csg_op::Intersection, true, true));

  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Difference, false, false));
  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Difference, false, true));
  EXPECT_TRUE(qt::csg_solid(qt::Csg_op::Difference, true, false));
  EXPECT_FALSE(qt::csg_solid(qt::Csg_op::Difference, true, true));
}

TEST(Csg, CoplanarPolicyKeepsOneSameFacingCopy)
{
  EXPECT_TRUE(qt::csg_keep_coplanar_same_facing(qt::Csg_op::Union, true));
  EXPECT_FALSE(qt::csg_keep_coplanar_same_facing(qt::Csg_op::Union, false));
  EXPECT_TRUE(qt::csg_keep_coplanar_same_facing(qt::Csg_op::Intersection, true));
  EXPECT_FALSE(qt::csg_keep_coplanar_same_facing(qt::Csg_op::Intersection, false));
  EXPECT_FALSE(qt::csg_keep_coplanar_same_facing(qt::Csg_op::Difference, true));
  EXPECT_FALSE(qt::csg_keep_coplanar_same_facing(qt::Csg_op::Difference, false));

  EXPECT_FALSE(qt::csg_keep_coplanar_opposite_facing(qt::Csg_op::Union, true));
  EXPECT_FALSE(qt::csg_keep_coplanar_opposite_facing(qt::Csg_op::Union, false));
  EXPECT_TRUE(qt::csg_keep_coplanar_opposite_facing(qt::Csg_op::Difference, true));
  EXPECT_FALSE(qt::csg_keep_coplanar_opposite_facing(qt::Csg_op::Difference, false));
}

TEST(Csg, OperationsReturnTheFixtureFragments)
{
  const Csg_box a = csg_fixture_corner_a();
  const Csg_box b = csg_fixture_corner_b();
  EXPECT_EQ(csg_union(a, b).size(), csg_fixture_fragments(a, b, qt::Csg_op::Union).size());
  EXPECT_EQ(csg_intersection(a, b).size(), csg_fixture_fragments(a, b, qt::Csg_op::Intersection).size());
  EXPECT_EQ(csg_difference(a, b).size(), csg_fixture_fragments(a, b, qt::Csg_op::Difference).size());
}

TEST(Csg, CornerOverlapFixturesMatchIndependentVolumeAndArea)
{
  const Csg_box a = csg_fixture_corner_a();
  const Csg_box b = csg_fixture_corner_b();
  EXPECT_NEAR(csg_overlap_volume(a, b), 1.0f, 1e-5f);
  expect_pair_(a, b, qt::Csg_op::Union, 42.0f);
  expect_pair_(a, b, qt::Csg_op::Intersection, 6.0f);
  expect_pair_(a, b, qt::Csg_op::Difference, 24.0f);

  const std::vector<Csg_fragment> diff    = csg_fixture_fragments(a, b, qt::Csg_op::Difference);
  int                             flipped = 0;
  for (const Csg_fragment& frag : diff)
  {
    if (!frag.flipped)
      continue;

    EXPECT_EQ(frag.source, Csg_brush_id::B);
    ++flipped;
  }
  EXPECT_EQ(flipped, 3);
}

TEST(Csg, AlignedOverlapCoplanarFixturesMatchIndependentVolumeAndArea)
{
  const Csg_box a = csg_fixture_aligned_a();
  const Csg_box b = csg_fixture_aligned_b();
  EXPECT_NEAR(csg_overlap_volume(a, b), 4.0f, 1e-5f);
  expect_pair_(a, b, qt::Csg_op::Union, 32.0f);
  expect_pair_(a, b, qt::Csg_op::Intersection, 16.0f);
  expect_pair_(a, b, qt::Csg_op::Difference, 16.0f);
}

TEST(Csg, TouchingBoxesDropSharedOppositeFacesOnUnion)
{
  const Csg_box a = csg_fixture_touch_a();
  const Csg_box b = csg_fixture_touch_b();
  EXPECT_NEAR(csg_overlap_volume(a, b), 0.0f, 1e-5f);
  expect_pair_(a, b, qt::Csg_op::Union, 10.0f);
  EXPECT_TRUE(csg_fixture_fragments(a, b, qt::Csg_op::Intersection).empty());
  expect_pair_(a, b, qt::Csg_op::Difference, 6.0f);

  const std::vector<Csg_fragment> uni = csg_fixture_fragments(a, b, qt::Csg_op::Union);
  for (const Csg_fragment& frag : uni)
  {
    const bool shared =
        (frag.source == Csg_brush_id::A && frag.face == 1) || (frag.source == Csg_brush_id::B && frag.face == 0);
    EXPECT_FALSE(shared);
  }
}

TEST(Csg, BoxFacesPointOutOfTheSolid)
{
  const Csg_box box   = csg_fixture_corner_a();
  const auto    faces = csg_box_faces(box);
  ASSERT_EQ(faces.size(), 6u);
  EXPECT_NEAR(faces[0].normal().x, -1.0f, 1e-5f);
  EXPECT_NEAR(faces[1].normal().x, 1.0f, 1e-5f);
  EXPECT_NEAR(faces[2].normal().y, -1.0f, 1e-5f);
  EXPECT_NEAR(faces[3].normal().y, 1.0f, 1e-5f);
  EXPECT_NEAR(faces[4].normal().z, -1.0f, 1e-5f);
  EXPECT_NEAR(faces[5].normal().z, 1.0f, 1e-5f);
}

TEST(Csg, Clip2dKeepsInsideAndOutsidePieces)
{
  const std::vector<qt::Plane> square = qt::csg_square2d_planes(glm::vec2(0.0f, 0.0f), glm::vec2(2.0f, 2.0f));
  EXPECT_TRUE(qt::csg_point_in_brush2d(square, glm::vec2(1.0f, 1.0f)));
  EXPECT_FALSE(qt::csg_point_in_brush2d(square, glm::vec2(-0.5f, 1.0f)));

  const qt::Csg_seg2 through{{-1.0f, 1.0f}, {3.0f, 1.0f}};
  const auto     inside = qt::csg_clip_segment_inside(square, through);
  ASSERT_EQ(inside.size(), 1u);
  EXPECT_NEAR(qt::csg_seg2_length(inside[0]), 2.0f, 1e-4f);

  const auto outside = qt::csg_clip_segment_outside(square, through);
  ASSERT_EQ(outside.size(), 2u);
  EXPECT_NEAR(qt::csg_seg2_length(outside[0]) + qt::csg_seg2_length(outside[1]), 2.0f, 1e-4f);

  const qt::Csg_seg2 miss{{-1.0f, 3.0f}, {3.0f, 3.0f}};
  EXPECT_TRUE(qt::csg_clip_segment_inside(square, miss).empty());
  ASSERT_EQ(qt::csg_clip_segment_outside(square, miss).size(), 1u);
}

TEST(Csg, ConvexClipMatchesCornerBoxVolumes)
{
  const Csg_box a  = csg_fixture_corner_a();
  const Csg_box b  = csg_fixture_corner_b();
  const auto    fa = csg_shape_faces(Csg_shape::Box, a.min, a.max);
  const auto    fb = csg_shape_faces(Csg_shape::Box, b.min, b.max);
  EXPECT_NEAR(csg_fragments_volume(csg_clip_convex(qt::Csg_op::Union, fa, fb)), 15.0f, 0.05f);
  EXPECT_NEAR(csg_fragments_volume(csg_clip_convex(qt::Csg_op::Intersection, fa, fb)), 1.0f, 0.05f);
  EXPECT_NEAR(csg_fragments_volume(csg_clip_convex(qt::Csg_op::Difference, fa, fb)), 7.0f, 0.05f);
}

TEST(Csg, ShapesEmitClosedOutwardFaces)
{
  const glm::vec3 mn(0.0f, 0.0f, 0.0f);
  const glm::vec3 mx(2.0f, 2.0f, 2.0f);
  const glm::vec3 center  = 0.5f * (mn + mx);
  const Csg_shape kinds[] = {Csg_shape::Box, Csg_shape::Sphere, Csg_shape::Cone, Csg_shape::Tetrahedron, Csg_shape::Cylinder};
  for (Csg_shape kind : kinds)
  {
    const auto faces = csg_shape_faces(kind, mn, mx);
    ASSERT_FALSE(faces.empty());
    for (const qt::Convex_polygon& face : faces)
    {
      ASSERT_GE(face.vertices.size(), 3u);
      const glm::vec3 n   = face.normal();
      const glm::vec3 mid = (face.vertices[0] + face.vertices[1] + face.vertices[2]) / 3.0f;
      EXPECT_LT(glm::dot(n, center - mid), 0.0f);
    }
  }
}

TEST(Csg, SphereBoxDifferenceIsNonEmpty)
{
  const Csg_box a     = csg_fixture_corner_a();
  const Csg_box b     = csg_fixture_corner_b();
  const auto    fa    = csg_shape_faces(Csg_shape::Sphere, a.min, a.max);
  const auto    fb    = csg_shape_faces(Csg_shape::Box, b.min, b.max);
  const auto    frags = csg_clip_convex(qt::Csg_op::Difference, fa, fb);
  EXPECT_FALSE(frags.empty());
  EXPECT_GT(csg_fragments_volume(frags), 0.1f);
}

TEST(Csg, BrushBoxTreeClassifiesInsideSolid)
{
  const Csg_box   a     = csg_fixture_corner_a();
  const Csg_brush brush = csg_brush_box(a.min, a.max);
  EXPECT_TRUE(qt::classify_point_solid(brush.tree, glm::vec3(1.0f, 1.0f, 1.0f)));
  EXPECT_FALSE(qt::classify_point_solid(brush.tree, glm::vec3(-0.5f, 1.0f, 1.0f)));
  EXPECT_FALSE(qt::classify_point_solid(brush.tree, glm::vec3(1.0f, 1.0f, 2.5f)));
}

TEST(Csg, TreeClipMatchesCornerBoxVolumes)
{
  const Csg_box   a  = csg_fixture_corner_a();
  const Csg_box   b  = csg_fixture_corner_b();
  const Csg_brush ba = csg_brush_box(a.min, a.max, glm::mat4(1.0f), 0);
  const Csg_brush bb = csg_brush_box(b.min, b.max, glm::mat4(1.0f), 1);
  EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Union, ba, bb)), 15.0f, 0.05f);
  EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Intersection, ba, bb)), 1.0f, 0.05f);
  EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Difference, ba, bb)), 7.0f, 0.05f);
}

TEST(Csg, TreeClipMatchesAlignedAndTouchFixtures)
{
  {
    const Csg_brush ba = csg_brush_box(csg_fixture_aligned_a().min, csg_fixture_aligned_a().max);
    const Csg_brush bb = csg_brush_box(csg_fixture_aligned_b().min, csg_fixture_aligned_b().max);
    EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Union, ba, bb)), 12.0f, 0.05f);
    EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Intersection, ba, bb)), 4.0f, 0.05f);
    EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Difference, ba, bb)), 4.0f, 0.05f);
  }
  {
    const Csg_brush ba = csg_brush_box(csg_fixture_touch_a().min, csg_fixture_touch_a().max);
    const Csg_brush bb = csg_brush_box(csg_fixture_touch_b().min, csg_fixture_touch_b().max);
    EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Union, ba, bb)), 2.0f, 0.05f);
    EXPECT_TRUE(csg_clip(qt::Csg_op::Intersection, ba, bb).empty());
    EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Difference, ba, bb)), 1.0f, 0.05f);
  }
}

TEST(Csg, BrushReuseAfterCopyTreeAndDeletedFlags)
{
  Csg_brush a    = csg_brush_box(csg_fixture_corner_a().min, csg_fixture_corner_a().max);
  Csg_brush b    = csg_brush_box(csg_fixture_corner_b().min, csg_fixture_corner_b().max);
  qt::Bsp_tree  copy = csg_copy_tree(a.tree);
  EXPECT_EQ(copy.nodes.size(), a.tree.nodes.size());
  EXPECT_TRUE(qt::classify_point_solid(copy, glm::vec3(1.0f, 1.0f, 1.0f)));

  std::vector<qt::Convex_polygon> polys = a.faces;
  std::vector<uint8_t>        deleted(polys.size(), 0);
  csg_clip_polys_to_tree(polys, deleted, b.tree, false, qt::Csg_op::Union, true);
  size_t survivors = 0;
  for (size_t i = 0; i < polys.size(); ++i)
  {
    if (deleted[i] == 0)
      ++survivors;
  }
  EXPECT_GT(survivors, 0u);
  EXPECT_TRUE(qt::classify_point_solid(a.tree, glm::vec3(1.0f, 1.0f, 1.0f)));
  EXPECT_NEAR(csg_fragments_volume(csg_clip(qt::Csg_op::Difference, a, b)), 7.0f, 0.05f);
}

TEST(Csg, InvertPolysFlipsFacing)
{
  const Csg_brush                   brush   = csg_brush_box({0, 0, 0}, {1, 1, 1});
  const std::vector<qt::Convex_polygon> flipped = csg_invert_polys(brush.faces);
  ASSERT_EQ(flipped.size(), brush.faces.size());
  for (size_t i = 0; i < flipped.size(); ++i)
    EXPECT_LT(glm::dot(flipped[i].normal(), brush.faces[i].normal()), 0.0f);
}

TEST(Csg, ScriptedRoomsWorldIsSealedAndRoundTrips)
{
  Csg_world_timings                 timings;
  const std::vector<qt::Convex_polygon> polys = csg_scripted_rooms_world(timings);
  EXPECT_FALSE(polys.empty()) << "frag=" << timings.fragment_count;
  EXPECT_TRUE(timings.sealed) << timings.validate_message;
  EXPECT_GT(timings.leaf_count, 1u) << "need multiple leaves for a doorway; got " << timings.leaf_count;
  EXPECT_GT(timings.portal_count, 0u) << "leaves=" << timings.leaf_count << " frags=" << timings.fragment_count;
  EXPECT_GT(timings.pvs_visible_pairs, 0u);

  qt::Compiled_world world;
  world.tree = compile_bsp_leaf(polys);
  glm::vec3 lo;
  glm::vec3 hi;
  polygon_bounds(polys, lo, hi);
  const qt::Portal_set set     = qt::build_portals(world.tree, lo, hi);
  Pvs_portals      portals = make_one_way_portals(set);
  calculate_pvs(portals);
  const Pvs_leaf_output leaf_out = write_leaf_pvs(portals, world.tree.leaves.size());
  world.pvs                      = leaf_out.decoded;
  for (size_t i = 0; i < world.tree.leaves.size(); ++i)
    world.tree.leaves[i].pvs_row = static_cast<uint32_t>(i);

  std::vector<uint8_t> bytes;
  std::string          error;
  ASSERT_TRUE(qt::save_world(world, bytes, error)) << error;
  qt::Compiled_world loaded;
  ASSERT_TRUE(qt::load_world(bytes.data(), bytes.size(), loaded, error)) << error;
  EXPECT_EQ(loaded.tree.leaves.size(), world.tree.leaves.size());
  EXPECT_EQ(loaded.pvs.bits, world.pvs.bits);
}

TEST(Csg, GeneratedRoomsWorldIsSealed)
{
  EXPECT_EQ(csg_rooms_clamp_count(0), 1);
  EXPECT_EQ(csg_rooms_clamp_count(99), 99);
  EXPECT_EQ(csg_rooms_clamp_count(50), 50);
  EXPECT_EQ(csg_generate_rooms_world(99).size(), csg_generate_rooms_world(8).size());

  for (int n : {1, 2, 4})
  {
    Csg_world_timings                 timings;
    const std::vector<qt::Convex_polygon> polys = csg_generate_rooms_world(n, timings);
    EXPECT_FALSE(polys.empty()) << "rooms=" << n << " frag=" << timings.fragment_count;
    EXPECT_TRUE(timings.sealed) << "rooms=" << n << " " << timings.validate_message;
    if (n == 1)
    {
      EXPECT_GE(timings.leaf_count, 1u);
    }
    else
    {
      EXPECT_GT(timings.leaf_count, 1u) << "rooms=" << n;
      EXPECT_GT(timings.portal_count, 0u) << "rooms=" << n;
    }
    EXPECT_GT(timings.pvs_visible_pairs, 0u) << "rooms=" << n;
  }
}

TEST(Csg, RandomRoomsWorldIsSeededAndSealed)
{
  Csg_world_timings         a_timings;
  Csg_world_timings         b_timings;
  const Csg_generated_world a = csg_generate_random_world(4, 7u, a_timings);
  const Csg_generated_world b = csg_generate_random_world(4, 7u, b_timings);
  EXPECT_EQ(a.polygons.size(), b.polygons.size());
  ASSERT_EQ(a.polygons.size(), b.polygons.size());
  for (size_t i = 0; i < a.polygons.size(); ++i)
    EXPECT_EQ(a.polygons[i].vertices, b.polygons[i].vertices);
  EXPECT_FLOAT_EQ(a.spawn.x, b.spawn.x);
  EXPECT_FLOAT_EQ(a.spawn.y, b.spawn.y);
  EXPECT_FLOAT_EQ(a.spawn.z, b.spawn.z);
  EXPECT_TRUE(a_timings.sealed) << a_timings.validate_message;
  EXPECT_GT(a_timings.leaf_count, 1u);
  EXPECT_GT(a_timings.portal_count, 0u);

  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(a.polygons);
  EXPECT_GE(qt::bsp_find_leaf(tree, a.spawn), 0);
  EXPECT_GE(qt::bsp_find_leaf(tree, a.look_target), 0);

  for (uint32_t seed : {1u, 3u, 11u})
  {
    Csg_world_timings         timings;
    const Csg_generated_world world = csg_generate_random_world(3, seed, timings);
    EXPECT_FALSE(world.polygons.empty()) << "seed=" << seed;
    EXPECT_TRUE(timings.sealed) << "seed=" << seed << " " << timings.validate_message;
  }
}

TEST(Csg, RandomRoomsSweepStaysSealed)
{
  for (int n : {2, 3, 4, 5, 6})
  {
    for (uint32_t seed = 1; seed <= 6; ++seed)
    {
      Csg_world_timings         timings;
      const Csg_generated_world world = csg_generate_random_world(n, seed, timings);
      EXPECT_FALSE(world.polygons.empty()) << "n=" << n << " seed=" << seed;
      EXPECT_TRUE(timings.sealed) << "n=" << n << " seed=" << seed << " " << timings.validate_message;
    }
  }
}

TEST(Csg, RandomRoomsFiveSeedOneHallsStayOnWalls)
{
  Csg_world_timings         timings;
  const Csg_generated_world world = csg_generate_random_world(5, 1u, timings);
  EXPECT_FALSE(world.polygons.empty());
  EXPECT_TRUE(timings.sealed) << timings.validate_message;

  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world.polygons);
  EXPECT_GE(qt::bsp_find_leaf(tree, world.spawn), 0);

  // The old centerline L-halls opened room 4's north wall and sliced room 1's east corner.
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(25.00f, 40.70f, 1.50f))) << "room 4 north wall";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(17.20f, 44.20f, 1.50f))) << "room 1 east wall";
  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(16.00f, 41.50f, 1.20f))) << "hall south of room 1";
  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(15.00f, 44.62f, 1.50f))) << "room 1 interior";
}

TEST(Csg, GenParamsClampKeepsRangesOrdered)
{
  Csg_gen_params p;
  p.room_min_m     = 30.0f;
  p.room_max_m     = 1.0f;
  p.hall_len_min_m = 50.0f;
  p.hall_len_max_m = 2.0f;
  p.hall_width_m   = 9.0f;
  p.room_height_m  = 1.0f;
  p.hall_height_m  = 9.0f;
  p.room_count     = 500;

  const Csg_gen_params c = csg_gen_params_clamp(p);
  EXPECT_EQ(c.room_count, 100);
  EXPECT_LE(c.room_min_m, c.room_max_m);
  EXPECT_LE(c.hall_len_min_m, c.hall_len_max_m);
  EXPECT_LE(c.hall_width_m, c_csg_hall_width_hi);
  EXPECT_GE(c.room_min_m, c.hall_width_m);
  EXPECT_LT(c.hall_height_m, c.room_height_m);

  const Csg_gen_params again = csg_gen_params_clamp(c);
  EXPECT_FLOAT_EQ(again.room_min_m, c.room_min_m);
  EXPECT_FLOAT_EQ(again.hall_len_max_m, c.hall_len_max_m);
  EXPECT_FLOAT_EQ(again.hall_height_m, c.hall_height_m);
}

TEST(Csg, RandomRoomsHonorSizeAndHallParams)
{
  Csg_gen_params p;
  p.room_count     = 4;
  p.room_min_m     = 3.0f;
  p.room_max_m     = 3.5f;
  p.hall_len_min_m = 2.0f;
  p.hall_len_max_m = 6.0f;
  p.hall_width_m   = 1.5f;
  p.room_height_m  = 3.0f;
  p.hall_height_m  = 2.0f;
  for (uint32_t seed = 1; seed <= 4; ++seed)
  {
    p.seed = seed;
    Csg_world_timings         timings;
    const Csg_generated_world world = csg_generate_random_world(p, timings);
    EXPECT_FALSE(world.polygons.empty()) << "seed=" << seed;
    EXPECT_TRUE(timings.sealed) << "seed=" << seed << " " << timings.validate_message;
  }
}

TEST(Csg, ScaledStairWorldSealsWithoutAHairline)
{
  // 7 in / 11 in steps do not land on the 0.25 m wall grid. A step that misses a crossing wall by a
  // fraction of a millimeter used to leave a hairline whose back sample was empty.
  for (int rooms : {20, 50})
  {
    for (uint32_t seed = 1; seed <= 3; ++seed)
    {
      Csg_gen_params p;
      p.room_count                    = rooms;
      p.seed                          = seed;
      const Csg_generated_world world = csg_generate_random_world(p);
      ASSERT_FALSE(world.polygons.empty()) << "rooms=" << rooms << " seed=" << seed;
      const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world.polygons);
      glm::vec3           lo(0.0f);
      glm::vec3           hi(1.0f);
      polygon_bounds(world.polygons, lo, hi);
      const World_check check = validate_compiled_world(tree, lo, hi);
      EXPECT_TRUE(check.ok) << "rooms=" << rooms << " seed=" << seed << " " << check.message;
    }
  }
}

TEST(Csg, RoomsAndLevelsClampToMax)
{
  EXPECT_EQ(csg_rooms_clamp_count(100), 100);
  EXPECT_EQ(csg_rooms_clamp_count(101), 100);
  EXPECT_EQ(c_csg_rooms_max, 100);
  EXPECT_EQ(c_csg_levels_max, 10);

  Csg_gen_params p;
  p.room_count = 500;
  p.levels     = 99;
  const Csg_gen_params c = csg_gen_params_clamp(p);
  EXPECT_EQ(c.room_count, 100);
  EXPECT_EQ(c.levels, 10);
}

TEST(Csg, RandomRoomsMaxCountBuildsAndSeals)
{
  Csg_gen_params p;
  p.room_count = 50;
  p.seed       = 1;
  Csg_world_timings         timings;
  const Csg_generated_world world = csg_generate_random_world(p, timings);
  EXPECT_EQ(world.room_count, 50);
  EXPECT_FALSE(world.polygons.empty());
  EXPECT_TRUE(timings.sealed) << timings.validate_message;
}

TEST(Csg, StairWorldsSealAndClimb)
{
  int worlds_with_stairs = 0;
  for (int n : {3, 5, 7})
  {
    for (uint32_t seed = 1; seed <= 6; ++seed)
    {
      Csg_gen_params p;
      p.room_count   = n;
      p.seed         = seed;
      p.levels       = 3;
      p.stair_chance = 1.0f;
      Csg_world_timings         timings;
      const Csg_generated_world world = csg_generate_random_world(p, timings);
      EXPECT_FALSE(world.polygons.empty()) << "n=" << n << " seed=" << seed;
      EXPECT_TRUE(timings.sealed) << "n=" << n << " seed=" << seed << " " << timings.validate_message;
      EXPECT_GE(world.level_count, 1);
      EXPECT_LE(world.level_count, 3);
      if (world.stair_count > 0)
      {
        ++worlds_with_stairs;
        EXPECT_GE(world.level_count, 2) << "n=" << n << " seed=" << seed;
      }
    }
  }
  EXPECT_GT(worlds_with_stairs, 0);
}

TEST(Csg, StairHallLiftsTheFloor)
{
  // Two rooms, one level apart: the first seed that builds a staircase must have spawn and look target
  // at different heights, and the look target must sit in open space.
  bool found = false;
  for (uint32_t seed = 1; seed <= 30 && !found; ++seed)
  {
    Csg_gen_params p;
    p.room_count                    = 2;
    p.seed                          = seed;
    p.levels                        = 2;
    p.stair_chance                  = 1.0f;
    const Csg_generated_world world = csg_generate_random_world(p);
    if (world.stair_count == 1)
    {
      found = true;
      EXPECT_EQ(world.level_count, 2);
      EXPECT_NE(world.spawn.z, world.look_target.z);
      EXPECT_NEAR(std::abs(world.spawn.z - world.look_target.z), p.level_rise_m, 1.0e-3f);
      const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world.polygons);
      EXPECT_GE(qt::bsp_find_leaf(tree, world.spawn), 0);
      EXPECT_GE(qt::bsp_find_leaf(tree, world.look_target), 0);
      EXPECT_FALSE(qt::classify_point_solid(tree, world.look_target));
      EXPECT_FALSE(qt::classify_point_solid(tree, world.spawn));
    }
  }
  EXPECT_TRUE(found);
}

TEST(Csg, FlatLegacyOverloadStaysFlat)
{
  const Csg_generated_world world = csg_generate_random_world(5, 1u);
  EXPECT_EQ(world.stair_count, 0);
  EXPECT_EQ(world.level_count, 1);
}

// Two parallel staircases whose risers share planes. The faces on one plane face opposite ways, so a
// polygon outside the first node's faces can still lie on a face stored behind it.
TEST(Csg, ParallelStairsShareRiserPlanes)
{
  struct Box
  {
    float x0, x1, y0, y1, z0, z1;
  };
  const std::vector<Box> boxes = {
      {22.25f, 26.5f, 9.25f, 13.75f, 0.25f, 2.75f},         {2.25f, 7.5f, 12.0f, 16.25f, 1.75f, 4.25f},
      {14.0f, 18.75f, 15.25f, 19.25f, 1.75f, 4.25f},        {22.250f, 24.375f, 12.250f, 13.250f, 0.250f, 2.200f},
      {21.950f, 22.250f, 12.250f, 13.250f, 0.500f, 2.450f}, {21.650f, 21.950f, 12.250f, 13.250f, 0.750f, 2.700f},
      {21.350f, 21.650f, 12.250f, 13.250f, 1.000f, 2.950f}, {21.050f, 21.350f, 12.250f, 13.250f, 1.250f, 3.200f},
      {20.750f, 21.050f, 12.250f, 13.250f, 1.500f, 3.450f}, {20.450f, 20.750f, 12.250f, 13.250f, 1.750f, 3.700f},
      {4.875f, 20.450f, 12.250f, 13.250f, 1.750f, 3.700f},  {16.000f, 17.000f, 11.000f, 17.250f, 1.750f, 3.700f},
      {22.250f, 24.375f, 11.000f, 12.000f, 0.250f, 2.200f}, {21.950f, 22.250f, 11.000f, 12.000f, 0.500f, 2.450f},
      {21.650f, 21.950f, 11.000f, 12.000f, 0.750f, 2.700f}, {21.350f, 21.650f, 11.000f, 12.000f, 1.000f, 2.950f},
      {21.050f, 21.350f, 11.000f, 12.000f, 1.250f, 3.200f}, {20.750f, 21.050f, 11.000f, 12.000f, 1.500f, 3.450f},
      {20.450f, 20.750f, 11.000f, 12.000f, 1.750f, 3.700f}, {16.000f, 20.450f, 11.000f, 12.000f, 1.750f, 3.700f},
  };

  Csg_brush solid = csg_brush_box({0, 0, 0}, {30, 22, 6}, glm::mat4(1.0f), 0);
  int       id    = 1;
  for (const Box& b : boxes)
  {
    const Csg_brush             cavity = csg_brush_box({b.x0, b.y0, b.z0}, {b.x1, b.y1, b.z1}, glm::mat4(1.0f), id);
    std::vector<qt::Convex_polygon> faces;
    for (const Csg_fragment& f : csg_clip(qt::Csg_op::Difference, solid, cavity))
      faces.push_back(f.polygon);
    solid = csg_brush_from_faces(faces, glm::mat4(1.0f), 100 + id);
    ++id;
  }

  // On the x = 20.75 plane between the two steps only the floor riser (z 1.5..1.75) and the ceiling riser
  // (z 3.45..3.7) remain. Nothing may span the open overlap z 1.75..3.45.
  int risers = 0;
  for (const qt::Convex_polygon& poly : solid.faces)
  {
    if (std::abs(poly.vertices[0].x - 20.75f) < 1.0e-3f && std::abs(poly.normal().x) > 0.9f)
    {
      ++risers;
      float zmin = 1.0e9f;
      float zmax = -1.0e9f;
      for (const glm::vec3& v : poly.vertices)
      {
        zmin = std::min(zmin, v.z);
        zmax = std::max(zmax, v.z);
      }
      const bool floor_riser   = zmin > 1.499f && zmax < 1.751f;
      const bool ceiling_riser = zmin > 3.449f && zmax < 3.701f;
      EXPECT_TRUE(floor_riser || ceiling_riser) << "z " << zmin << ".." << zmax;
    }
  }
  EXPECT_EQ(risers, 4);
}

// Sloped stair ceilings add tilted faces; a flat roof keeps every face axis-aligned.
TEST(Csg, StairCeilingModesSlopeOrStayFlat)
{
  const auto tilted_faces = [](const Csg_generated_world& world)
  {
    size_t tilted = 0;
    for (const qt::Convex_polygon& poly : world.polygons)
      if (const glm::vec3 n = poly.normal(); std::abs(n.z) > 0.01f && std::abs(n.z) < 0.99f)
        ++tilted;
    return tilted;
  };

  int sloped_worlds = 0;
  for (uint32_t seed = 1; seed <= 12; ++seed)
  {
    Csg_gen_params p;
    p.room_count   = 3;
    p.seed         = seed;
    p.levels       = 2;
    p.stair_chance = 1.0f;

    p.stair_ceiling = c_csg_stair_ceiling_sloped;
    Csg_world_timings         t_sloped;
    const Csg_generated_world sloped = csg_generate_random_world(p, t_sloped);
    EXPECT_TRUE(t_sloped.sealed) << "sloped seed=" << seed << " " << t_sloped.validate_message;

    p.stair_ceiling = c_csg_stair_ceiling_flat;
    Csg_world_timings         t_flat;
    const Csg_generated_world flat = csg_generate_random_world(p, t_flat);
    EXPECT_TRUE(t_flat.sealed) << "flat seed=" << seed << " " << t_flat.validate_message;
    EXPECT_EQ(tilted_faces(flat), 0u) << "seed=" << seed;

    if (sloped.stair_count > 0)
    {
      ++sloped_worlds;
      EXPECT_GT(tilted_faces(sloped), 0u) << "seed=" << seed;
    }
  }
  EXPECT_GT(sloped_worlds, 0);

  Csg_gen_params random_mode;
  random_mode.stair_ceiling = 99;
  EXPECT_EQ(csg_gen_params_clamp(random_mode).stair_ceiling, c_csg_stair_ceiling_random);
}

// The standing box is 1.64 m below the eyes. A stair riser is shorter than that, so an eye-height ray
// clears it; the box must still report the overlap.
TEST(Csg, StairRiserOverlapsTheStandingBox)
{
  constexpr float c_half_xy  = 0.25f;
  constexpr float c_below    = 1.6383f;
  constexpr float c_above    = 0.1143f;
  constexpr float c_eye_rise = 1.6383f;

  bool found = false;
  for (uint32_t seed = 1; seed <= 20 && !found; ++seed)
  {
    Csg_gen_params p;
    p.room_count                    = 2;
    p.seed                          = seed;
    p.levels                        = 2;
    p.stair_chance                  = 1.0f;
    const Csg_generated_world world = csg_generate_random_world(p);
    if (world.stair_count < 1)
      continue;

    const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world.polygons);
    for (const qt::Convex_polygon& poly : world.polygons)
    {
      const glm::vec3 n = poly.normal();
      if (std::abs(n.z) > 0.1f || std::abs(n.x) + std::abs(n.y) < 0.9f)
        continue;

      float     z0 = poly.vertices[0].z;
      float     z1 = z0;
      glm::vec3 mid(0.0f);
      for (const glm::vec3& v : poly.vertices)
      {
        z0 = std::min(z0, v.z);
        z1 = std::max(z1, v.z);
        mid += v;
      }
      mid /= static_cast<float>(poly.vertices.size());
      if (z1 - z0 < 0.15f || z1 - z0 > 0.22f)
        continue;

      if (z1 > world.spawn.z - 0.05f)
        continue; // the riser top is below the eyes, so an eye-height ray can miss it

      const glm::vec3 eye_clear = glm::vec3(mid.x, mid.y, z0 + c_eye_rise) + n * (c_half_xy + 0.05f);
      const glm::vec3 eye_hit   = glm::vec3(mid.x, mid.y, z0 + c_eye_rise) - n * 0.05f;
      const glm::vec3 half(c_half_xy, c_half_xy, 0.5f * (c_below + c_above));
      auto            box_of = [&](const glm::vec3& eye, glm::vec3& mins, glm::vec3& maxs)
      {
        glm::vec3 center = eye;
        center.z         = eye.z + 0.5f * (c_above - c_below);
        mins             = center - half;
        maxs             = center + half;
      };

      glm::vec3 clear_min, clear_max, hit_min, hit_max;
      box_of(eye_clear, clear_min, clear_max);
      box_of(eye_hit, hit_min, hit_max);
      if (qt::classify_point_solid(tree, eye_clear) || qt::classify_point_solid(tree, eye_hit))
        continue;

      found = true;
      EXPECT_FALSE(qt::bsp_aabb_overlaps_solid(tree, clear_min, clear_max)) << "seed=" << seed;
      EXPECT_TRUE(qt::bsp_aabb_overlaps_solid(tree, hit_min, hit_max)) << "seed=" << seed;
      EXPECT_TRUE(qt::line_of_sight_clear(tree, eye_clear, eye_hit)) << "seed=" << seed;
      break;
    }
  }
  EXPECT_TRUE(found);
}
