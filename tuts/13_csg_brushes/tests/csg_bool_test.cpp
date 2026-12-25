#include "bsp_compile_leaf.h"
#include <bsp/query.h> // lesson 04
#include <csg/bool.h> // lesson 12
#include "csg_brush.h"
#include "csg_clip.h"
#include <csg/clip2d.h> // lesson 12
#include "csg_clip_convex.h"
#include "csg_fixture.h"
#include "csg_shape.h"
#include "csg_world.h"
#include <portal/ops.h> // lesson 07
#include "pvs_calc.h"
#include "render_overlay.h"
#include <world/io.h> // lesson 11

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
  const Csg_box a = csg_fixture_corner_a();
  const Csg_box b = csg_fixture_corner_b();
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
  const glm::vec3 center = 0.5f * (mn + mx);
  const Csg_shape kinds[] = {Csg_shape::Box, Csg_shape::Sphere, Csg_shape::Cone, Csg_shape::Tetrahedron,
                             Csg_shape::Cylinder};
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
  const Csg_box a = csg_fixture_corner_a();
  const Csg_box b = csg_fixture_corner_b();
  const auto    fa = csg_shape_faces(Csg_shape::Sphere, a.min, a.max);
  const auto    fb = csg_shape_faces(Csg_shape::Box, b.min, b.max);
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
  const Csg_box   a = csg_fixture_corner_a();
  const Csg_box   b = csg_fixture_corner_b();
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
  Csg_brush a = csg_brush_box(csg_fixture_corner_a().min, csg_fixture_corner_a().max);
  Csg_brush b = csg_brush_box(csg_fixture_corner_b().min, csg_fixture_corner_b().max);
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
  const Csg_brush             brush = csg_brush_box({0, 0, 0}, {1, 1, 1});
  const std::vector<qt::Convex_polygon> flipped = csg_invert_polys(brush.faces);
  ASSERT_EQ(flipped.size(), brush.faces.size());
  for (size_t i = 0; i < flipped.size(); ++i)
    EXPECT_LT(glm::dot(flipped[i].normal(), brush.faces[i].normal()), 0.0f);
}

TEST(Csg, ScriptedRoomsWorldIsSealedAndRoundTrips)
{
  Csg_world_timings timings;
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
