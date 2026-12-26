#include <geom/mesh.h>

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace
{
qt::Convex_polygon make_polygon(std::vector<glm::vec3> verts)
{
  qt::Convex_polygon p;
  p.vertices = std::move(verts);
  return p;
}

// Unit square in the XY plane, counterclockwise seen from +Z, so the normal is +Z.
qt::Convex_polygon ccw_quad() { return make_polygon({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}); }
} // namespace

TEST(GeomPolygon, QuadFanGivesTwoTriangles) { EXPECT_EQ(qt::triangulate_fan(4).size(), 2u * 3u); }

TEST(GeomPolygon, PentagonFanGivesThreeTriangles) { EXPECT_EQ(qt::triangulate_fan(5).size(), 3u * 3u); }

TEST(GeomPolygon, FanUsesOriginalVertexOrder)
{
  const std::vector<uint32_t> idx      = qt::triangulate_fan(5);
  const std::vector<uint32_t> expected = {0, 1, 2, 0, 2, 3, 0, 3, 4};
  EXPECT_EQ(idx, expected);
}

TEST(GeomPolygon, DegenerateFanIsEmpty) { EXPECT_TRUE(qt::triangulate_fan(2).empty()); }

TEST(GeomPolygon, CcwQuadNormalIsPlusZ)
{
  const glm::vec3 n = ccw_quad().normal();
  EXPECT_NEAR(n.x, 0.0f, 1e-6f);
  EXPECT_NEAR(n.y, 0.0f, 1e-6f);
  EXPECT_NEAR(n.z, 1.0f, 1e-6f);
}

TEST(GeomPolygon, ReversedWindingFlipsNormal)
{
  qt::Convex_polygon reversed = make_polygon({{0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0}});
  EXPECT_LT(reversed.normal().z, 0.0f);
}

TEST(GeomPolygon, TriangleNormalsAgreeWithPolygonNormal)
{
  // Convex pentagon on the tilted plane z = 0.3 x + 0.2 y, so the normal is not axis-aligned.
  qt::Convex_polygon  p = make_polygon({{0, 0, 0}, {2, 0, 0.6f}, {2.5f, 1, 0.95f}, {1, 2, 0.7f}, {-0.5f, 1, 0.05f}});
  const glm::vec3 n = p.normal();

  const std::vector<uint32_t> idx = qt::triangulate_fan(p.vertices.size());
  ASSERT_EQ(idx.size() % 3, 0u);
  for (size_t t = 0; t < idx.size(); t += 3)
  {
    const glm::vec3& a     = p.vertices[idx[t + 0]];
    const glm::vec3& b     = p.vertices[idx[t + 1]];
    const glm::vec3& c     = p.vertices[idx[t + 2]];
    const glm::vec3  tri_n = glm::cross(b - a, c - a);
    EXPECT_GT(glm::dot(tri_n, n), 0.0f) << "triangle " << t / 3;
  }
}

TEST(GeomPolygon, BuildMeshCountsAndIndexRanges)
{
  std::vector<qt::Convex_polygon> polys = {ccw_quad(), make_polygon({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0.5f, 1.5f, 0}, {0, 1, 0}})};
  polys[1].color                    = glm::vec3(1, 0, 0);

  const qt::Mesh mesh = qt::build_mesh(polys);
  EXPECT_EQ(mesh.vertices.size(), 4u + 5u);
  EXPECT_EQ(mesh.triangle_indices.size(), 3u * (2u + 3u));
  EXPECT_EQ(mesh.edge_indices.size(), 2u * (4u + 5u));

  for (uint32_t i : mesh.triangle_indices)
    EXPECT_LT(i, mesh.vertices.size());
  for (uint32_t i : mesh.edge_indices)
    EXPECT_LT(i, mesh.vertices.size());

  // Second polygon's vertices carry its color and normal.
  EXPECT_EQ(mesh.vertices[4].color, glm::vec3(1, 0, 0));
  EXPECT_NEAR(mesh.vertices[4].normal.z, 1.0f, 1e-6f);
}

TEST(GeomPolygon, BuildMeshFollowsOrder)
{
  std::vector<qt::Convex_polygon> polys = {ccw_quad(), make_polygon({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0.5f, 1.5f, 0}, {0, 1, 0}})};
  polys[0].color                        = glm::vec3(0, 1, 0);
  polys[1].color                        = glm::vec3(1, 0, 0);

  const qt::Mesh listed = qt::build_mesh(polys);
  const qt::Mesh empty  = qt::build_mesh(polys, {});
  EXPECT_EQ(empty.vertices.size(), listed.vertices.size());
  EXPECT_EQ(empty.vertices[0].color, glm::vec3(0, 1, 0));

  const std::vector<uint32_t> order = {1, 0, 9};
  const qt::Mesh              mesh  = qt::build_mesh(polys, order);
  EXPECT_EQ(mesh.vertices.size(), 5u + 4u);
  EXPECT_EQ(mesh.vertices[0].color, glm::vec3(1, 0, 0));
  EXPECT_EQ(mesh.vertices[5].color, glm::vec3(0, 1, 0));
  EXPECT_EQ(mesh.triangle_indices.size(), 3u * (3u + 2u));
}

TEST(GeomPolygon, BuildMeshAppliesHighlightByPolygonIndex)
{
  std::vector<qt::Convex_polygon> polys = {ccw_quad(), make_polygon({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0.5f, 1.5f, 0}, {0, 1, 0}})};
  polys[0].color                        = glm::vec3(0, 1, 0);
  polys[1].color                        = glm::vec3(1, 0, 0);

  const std::vector<uint32_t> order     = {1, 0};
  const std::vector<uint8_t>  highlight = {qt::c_mesh_highlight_subtree, qt::c_mesh_highlight_node};
  const qt::Mesh              mesh      = qt::build_mesh(polys, order, highlight);
  EXPECT_EQ(mesh.vertices[0].color, glm::mix(glm::vec3(1, 0, 0), glm::vec3(1.0f, 0.9f, 0.1f), 0.85f));
  EXPECT_EQ(mesh.vertices[5].color, glm::mix(glm::vec3(0, 1, 0), glm::vec3(0.2f, 0.85f, 1.0f), 0.45f));
}

TEST(GeomPolygon, VertexLayoutIs36Bytes)
{
  EXPECT_EQ(sizeof(qt::Vertex), 36u);
  EXPECT_EQ(offsetof(qt::Vertex, color), 12u);
  EXPECT_EQ(offsetof(qt::Vertex, normal), 24u);
}

TEST(GeomPolygon, NormalSurvivesCollinearLeadingVertices)
{
  // First three vertices are collinear, which a three-point cross product cannot handle. Split pieces can look like this.
  qt::Convex_polygon  p = make_polygon({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {2, 1, 0}, {0, 1, 0}});
  const glm::vec3 n = p.normal();
  EXPECT_NEAR(n.z, 1.0f, 1e-6f);
  EXPECT_NEAR(p.area(), 2.0f, 1e-6f);
}

TEST(GeomPolygon, AreaOfUnitQuadIsOne) { EXPECT_NEAR(ccw_quad().area(), 1.0f, 1e-6f); }

TEST(GeomPolygon, NormalIgnoresWhichVertexComesFirst)
{
  qt::Convex_polygon  p  = make_polygon({{0, 0, 0}, {2, 0, 1}, {2, 3, 1}, {0, 3, 0}}); // tilted plane
  const glm::vec3 n0 = p.normal();
  std::rotate(p.vertices.begin(), p.vertices.begin() + 2, p.vertices.end());
  const glm::vec3 n1 = p.normal();
  EXPECT_LT(glm::length(n0 - n1), 1e-6f);
}

TEST(GeomPolygon, FarAxisAlignedWallKeepsAnAxisNormal)
{
  // A 50-room world puts walls near x = 287 m. Newell on those absolute coordinates used to tilt this
  // normal by about 5e-5, enough for a later split to shave a sliver off the neighboring ceiling.
  qt::Convex_polygon  wall = make_polygon({{287.25f, 117.191200f, 5.125000f},
                                       {287.25f, 117.191200f, 5.465909f},
                                       {287.25f, 117.470596f, 5.295457f},
                                       {287.25f, 117.470596f, 5.125000f}});
  const glm::vec3 n    = wall.normal();
  EXPECT_NEAR(std::abs(n.x), 1.0f, 1e-6f);
  EXPECT_NEAR(n.y, 0.0f, 1e-6f);
  EXPECT_NEAR(n.z, 0.0f, 1e-6f);
}
