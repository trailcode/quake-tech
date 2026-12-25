#include <geom/plane.h> // lesson 03

#include <geom/polygon.h> // lesson 02
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace
{
// Axis-aligned rectangle in the plane z = z, counterclockwise seen from +Z (normal +Z).
qt::Convex_polygon rect_xy(float x0, float x1, float y0, float y1, float z = 0.0f)
{
  qt::Convex_polygon p;
  p.vertices = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
  return p;
}

// Plane x = x0, front side toward +X.
qt::Plane plane_x(float x0) { return qt::plane_from_point_normal(glm::vec3(x0, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f)); }

float total_area(const std::vector<qt::Convex_polygon>& polys)
{
  float sum = 0.0f;
  for (const qt::Convex_polygon& p : polys)
    sum += p.area();
  return sum;
}
} // namespace

// --- Plane and point classification ----------------------------------------------------------------------------------

TEST(GeomPlane, SignedDistanceFrontIsPositive)
{
  const qt::Plane plane = qt::plane_from_point_normal(glm::vec3(0, 0, 1), glm::vec3(0, 0, 2)); // normalized to +Z
  EXPECT_NEAR(plane.normal.z, 1.0f, 1e-6f);
  EXPECT_NEAR(plane.signed_distance(glm::vec3(5, 5, 3)), 2.0f, 1e-6f);
  EXPECT_NEAR(plane.signed_distance(glm::vec3(5, 5, -1)), -2.0f, 1e-6f);
}

TEST(GeomPlane, ClassifyPointFrontBackOn)
{
  const qt::Plane plane = qt::plane_from_point_normal(glm::vec3(0, 0, 1), glm::vec3(0, 0, 1));
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(0, 0, 3)), qt::Side::Front);
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(0, 0, -3)), qt::Side::Back);
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(7, -2, 1)), qt::Side::On);
}

TEST(GeomPlane, EpsilonDecidesOn)
{
  const qt::Plane plane = qt::plane_from_point_normal(glm::vec3(0, 0, 1), glm::vec3(0, 0, 1));
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(0, 0, 1.0f + 0.5f * qt::c_plane_epsilon)), qt::Side::On);
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(0, 0, 1.0f - 0.5f * qt::c_plane_epsilon)), qt::Side::On);
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(0, 0, 1.0f + 2.0f * qt::c_plane_epsilon)), qt::Side::Front);
  EXPECT_EQ(qt::classify_point(plane, glm::vec3(0, 0, 1.0f - 2.0f * qt::c_plane_epsilon)), qt::Side::Back);
}

TEST(GeomPlane, PlaneFromPolygonUsesPolygonFront)
{
  const qt::Plane plane = qt::plane_from_polygon(rect_xy(0, 4, 0, 2, 2.5f)); // normal +Z at z = 2.5
  EXPECT_NEAR(plane.normal.z, 1.0f, 1e-6f);
  EXPECT_NEAR(plane.distance, 2.5f, 1e-6f);
}

TEST(GeomPlane, FlipSwapsFrontAndBack)
{
  const qt::Plane plane   = plane_x(1.0f);
  const qt::Plane flipped = qt::flip_plane(plane);
  const glm::vec3 p(5, 0, 0);
  EXPECT_EQ(qt::classify_point(plane, p), qt::Side::Front);
  EXPECT_EQ(qt::classify_point(flipped, p), qt::Side::Back);
}

// --- Polygon classification ------------------------------------------------------------------------------------------

TEST(GeomPlane, ClassifyPolygonAllFront)
{
  EXPECT_EQ(qt::classify_polygon(plane_x(0.0f), rect_xy(1, 2, 0, 1)), qt::Polygon_class::Front);
}

TEST(GeomPlane, ClassifyPolygonAllBack)
{
  EXPECT_EQ(qt::classify_polygon(plane_x(3.0f), rect_xy(1, 2, 0, 1)), qt::Polygon_class::Back);
}

TEST(GeomPlane, ClassifyPolygonSpanning)
{
  EXPECT_EQ(qt::classify_polygon(plane_x(1.5f), rect_xy(1, 2, 0, 1)), qt::Polygon_class::Spanning);
}

TEST(GeomPlane, ClassifyPolygonCoplanarIsOn)
{
  const qt::Plane plane = qt::plane_from_point_normal(glm::vec3(0, 0, 2), glm::vec3(0, 0, 1));
  EXPECT_EQ(qt::classify_polygon(plane, rect_xy(0, 1, 0, 1, 2.0f)), qt::Polygon_class::On);
}

TEST(GeomPlane, ClassifyPolygonNearlyCoplanarIsOn)
{
  // Every vertex within epsilon of the plane: still coplanar, not "spanning" (which would recurse forever later).
  const qt::Plane plane = qt::plane_from_point_normal(glm::vec3(0, 0, 2), glm::vec3(0, 0, 1));
  qt::Convex_polygon p  = rect_xy(0, 1, 0, 1, 2.0f);
  p.vertices[0].z += 0.4f * qt::c_plane_epsilon;
  p.vertices[2].z -= 0.4f * qt::c_plane_epsilon;
  EXPECT_EQ(qt::classify_polygon(plane, p), qt::Polygon_class::On);
}

TEST(GeomPlane, ClassifyPolygonTouchingFromFrontIsFront)
{
  // One edge lies on the plane, the rest is in front: front, not spanning.
  EXPECT_EQ(qt::classify_polygon(plane_x(1.0f), rect_xy(1, 2, 0, 1)), qt::Polygon_class::Front);
}

// --- Splitting -------------------------------------------------------------------------------------------------------

TEST(GeomPlane, SplitQuadPreservesTotalArea)
{
  const qt::Convex_polygon quad = rect_xy(0, 2, 0, 1);
  const qt::Polygon_split  s    = qt::split_polygon(plane_x(1.0f), quad);
  EXPECT_NEAR(s.front.area() + s.back.area(), quad.area(), 1e-5f);
  EXPECT_NEAR(s.front.area(), 1.0f, 1e-5f);
  EXPECT_NEAR(s.back.area(), 1.0f, 1e-5f);
  EXPECT_EQ(s.front.vertices.size(), 4u);
  EXPECT_EQ(s.back.vertices.size(), 4u);
}

TEST(GeomPlane, SplitPiecesLieOnTheirSides)
{
  const qt::Plane          plane = plane_x(0.5f);
  const qt::Polygon_split  s     = qt::split_polygon(plane, rect_xy(0, 2, 0, 1));
  for (const glm::vec3& v : s.front.vertices)
    EXPECT_GE(plane.signed_distance(v), -qt::c_plane_epsilon);
  for (const glm::vec3& v : s.back.vertices)
    EXPECT_LE(plane.signed_distance(v), qt::c_plane_epsilon);
}

TEST(GeomPlane, SplitPiecesShareTheSplitEdge)
{
  const qt::Plane         plane = plane_x(1.0f);
  const qt::Polygon_split s     = qt::split_polygon(plane, rect_xy(0, 2, 0, 1));

  auto on_plane_points = [&](const qt::Convex_polygon& p)
  {
    std::vector<glm::vec3> pts;
    for (const glm::vec3& v : p.vertices)
      if (qt::classify_point(plane, v) == qt::Side::On)
        pts.push_back(v);
    std::sort(pts.begin(), pts.end(), [](const glm::vec3& a, const glm::vec3& b) { return a.y < b.y; });
    return pts;
  };

  const std::vector<glm::vec3> front_edge = on_plane_points(s.front);
  const std::vector<glm::vec3> back_edge  = on_plane_points(s.back);
  ASSERT_EQ(front_edge.size(), 2u);
  ASSERT_EQ(back_edge.size(), 2u);
  for (size_t i = 0; i < 2; ++i)
    EXPECT_LT(glm::length(front_edge[i] - back_edge[i]), 1e-6f);
}

TEST(GeomPlane, SplitPreservesWindingAndColor)
{
  qt::Convex_polygon quad = rect_xy(0, 2, 0, 1);
  quad.color          = glm::vec3(0.2f, 0.4f, 0.6f);
  const qt::Polygon_split s = qt::split_polygon(plane_x(0.7f), quad);

  EXPECT_GT(glm::dot(s.front.normal(), quad.normal()), 0.999f);
  EXPECT_GT(glm::dot(s.back.normal(), quad.normal()), 0.999f);
  EXPECT_EQ(s.front.color, quad.color);
  EXPECT_EQ(s.back.color, quad.color);
}

TEST(GeomPlane, SplitPiecesInheritTheUsedFlag)
{
  // Lesson 06: both pieces of a used polygon are used (they lie on its plane), and of an unused one, unused.
  qt::Convex_polygon used = rect_xy(0, 2, 0, 1);
  used.used_as_splitter = true;
  const qt::Polygon_split used_split = qt::split_polygon(plane_x(0.7f), used);
  EXPECT_TRUE(used_split.front.used_as_splitter);
  EXPECT_TRUE(used_split.back.used_as_splitter);

  const qt::Convex_polygon unused = rect_xy(0, 2, 0, 1);
  const qt::Polygon_split  unused_split = qt::split_polygon(plane_x(0.7f), unused);
  EXPECT_FALSE(unused_split.front.used_as_splitter);
  EXPECT_FALSE(unused_split.back.used_as_splitter);
}

TEST(GeomPlane, SplitThroughAVertexGivesTwoTriangles)
{
  // Triangle with apex C on the plane x = 1; the plane cuts the opposite edge AB at (1, 0, 0).
  qt::Convex_polygon tri;
  tri.vertices = {{0, 0, 0}, {2, 0, 0}, {1, 2, 0}};
  const qt::Polygon_split s = qt::split_polygon(plane_x(1.0f), tri);

  EXPECT_EQ(s.front.vertices.size(), 3u);
  EXPECT_EQ(s.back.vertices.size(), 3u);
  EXPECT_NEAR(s.front.area() + s.back.area(), tri.area(), 1e-5f);
  EXPECT_NEAR(s.front.area(), 1.0f, 1e-5f);
}

TEST(GeomPlane, SplitDiagonalCutOfQuadMakesTriangleAndPentagon)
{
  // Plane x + y = 1.5 (normal (1,1,0)/sqrt2) clips one corner of the unit-ish square.
  const qt::Plane plane = qt::plane_from_point_normal(glm::vec3(1.5f, 0, 0), glm::vec3(1, 1, 0));
  const qt::Convex_polygon quad = rect_xy(0, 1, 0, 1);
  // Corner (1,1) is at distance (2 - 1.5)/sqrt2 > 0; the others are behind the plane. Triangle in front.
  const qt::Polygon_split s = qt::split_polygon(plane, quad);
  EXPECT_EQ(s.front.vertices.size(), 3u);
  EXPECT_EQ(s.back.vertices.size(), 5u);
  EXPECT_NEAR(s.front.area() + s.back.area(), quad.area(), 1e-5f);
}

// --- Partitioning and the test world ---------------------------------------------------------------------------------

namespace
{
} // namespace

TEST(GeomPlane, PartitionCountsAndAreaForWorldCutAtX3)
{
  const std::vector<qt::Convex_polygon> world = qt::build_two_room_doorway_world();
  const qt::Polygon_partition           part  = qt::partition_polygons(plane_x(3.0f), world);

  // Room A floor, ceiling, and two side walls span x = 3; doorway jambs/soffit and room B stay whole.
  EXPECT_EQ(part.split_count, 4u);
  EXPECT_EQ(part.on.size(), 0u);
  EXPECT_EQ(part.front.size() + part.back.size(), world.size() + part.split_count);
  EXPECT_NEAR(total_area(part.front) + total_area(part.back), total_area(world), 1e-3f);
}

TEST(GeomPlane, PartitionOnPlaneBucketHoldsTheSharedWallASide)
{
  // The plane x = 6 holds room A's three shared-wall strips. Doorway jambs lie in y = const planes and
  // the soffit in z = const, so they are Front or Back of x = 6 (their x-extent is classified per vertex
  // epsilon), not necessarily spanning.
  const std::vector<qt::Convex_polygon> world = qt::build_two_room_doorway_world();
  const qt::Polygon_partition           part  = qt::partition_polygons(plane_x(6.0f), world);

  EXPECT_EQ(part.on.size(), 3u);
  EXPECT_EQ(part.front.size() + part.back.size() + part.on.size(), world.size() + part.split_count);
}

TEST(GeomPlane, EveryWorldFaceIsOnItsOwnPlane)
{
  const std::vector<qt::Convex_polygon> world = qt::build_two_room_doorway_world();
  for (const qt::Convex_polygon& poly : world)
    EXPECT_EQ(qt::classify_polygon(qt::plane_from_polygon(poly), poly), qt::Polygon_class::On);
}
