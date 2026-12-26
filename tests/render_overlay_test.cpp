#include "render_overlay.h"

#include <bsp/compile_node.h>
#include <render/camera.h>
#include <geom/plane.h>
#include <world/test.h>

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
namespace
{
// Every vertex of `mesh` lies on `plane` and inside the box (with a small tolerance).
void expect_on_plane_inside_box(const qt::Mesh& mesh, const qt::Plane& plane, const glm::vec3& lo, const glm::vec3& hi)
{
  const float tol = 1e-4f;
  for (const qt::Vertex& v : mesh.vertices)
  {
    EXPECT_NEAR(plane.signed_distance(v.position), 0.0f, tol);
    EXPECT_TRUE(glm::all(glm::greaterThanEqual(v.position, lo - tol)));
    EXPECT_TRUE(glm::all(glm::lessThanEqual(v.position, hi + tol)));
  }
}
} // namespace

TEST(RenderOverlay, PolygonBoundsContainEveryVertex)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;
  for (const qt::Convex_polygon& polygon : world)
  {
    for (const glm::vec3& v : polygon.vertices)
      EXPECT_TRUE(glm::all(glm::lessThanEqual(lo, v)) && glm::all(glm::lessThanEqual(v, hi)));
  }
}

TEST(RenderOverlay, PlaneOverlayLiesOnPlaneInsideBox)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;

  const qt::Plane plane = qt::plane_from_point_normal(0.5f * (lo + hi), glm::vec3(0.0f, 1.0f, 0.0f));
  const qt::Mesh  mesh  = plane_overlay_mesh(plane, world_box, glm::vec3(1.0f, 0.9f, 0.1f), 0.0f);
  ASSERT_FALSE(mesh.triangle_indices.empty());
  expect_on_plane_inside_box(mesh, plane, lo, hi);
  for (const qt::Vertex& v : mesh.vertices)
    EXPECT_EQ(v.color, glm::vec3(1.0f, 0.9f, 0.1f));
}

TEST(RenderOverlay, PlaneOverlayIsEmptyWhenPlaneMissesBox)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;

  const qt::Plane plane = qt::plane_from_point_normal(hi + glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f));
  EXPECT_TRUE(plane_overlay_mesh(plane, world_box, glm::vec3(1.0f), 0.0f).triangle_indices.empty());
}

TEST(RenderOverlay, PlaneOverlayTrianglesFaceTheirPlaneNormal)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;

  // Oblique plane, so the basis does not line up with the axes.
  const qt::Plane plane = qt::plane_from_point_normal(0.5f * (lo + hi), glm::vec3(0.3f, -0.5f, 0.8f));
  const qt::Mesh  mesh  = plane_overlay_mesh(plane, world_box, glm::vec3(1.0f), 0.0f);
  ASSERT_FALSE(mesh.triangle_indices.empty());
  for (size_t t = 0; t + 2 < mesh.triangle_indices.size(); t += 3)
  {
    const glm::vec3 a = mesh.vertices[mesh.triangle_indices[t]].position;
    const glm::vec3 b = mesh.vertices[mesh.triangle_indices[t + 1]].position;
    const glm::vec3 c = mesh.vertices[mesh.triangle_indices[t + 2]].position;
    EXPECT_GT(glm::dot(glm::cross(b - a, c - a), plane.normal), 0.0f) << "triangle " << t / 3;
  }
}

TEST(RenderOverlay, EveryNodePlaneOverlayIsNonEmpty)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Bsp_tree                    tree  = qt::compile_bsp_node(world);
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;

  // Every splitter is a world polygon, so every node plane crosses the box.
  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    const qt::Plane& plane = tree.planes[static_cast<size_t>(tree.nodes[n].plane)];
    const qt::Mesh   mesh  = plane_overlay_mesh(plane, world_box, glm::vec3(1.0f), 0.0f);
    ASSERT_FALSE(mesh.triangle_indices.empty()) << "node " << n;
    expect_on_plane_inside_box(mesh, plane, lo, hi);
  }
}

TEST(RenderOverlay, PlaneOverlayLiftClearsBothSidesOfThePlane)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;

  const qt::Plane plane  = qt::plane_from_point_normal(0.5f * (lo + hi), glm::vec3(0.0f, 1.0f, 0.0f));
  const float lift_m = 0.01f;
  const qt::Mesh  mesh   = plane_overlay_mesh(plane, world_box, glm::vec3(1.0f), lift_m);
  ASSERT_FALSE(mesh.triangle_indices.empty());

  bool saw_front = false;
  bool saw_back  = false;
  for (const qt::Vertex& v : mesh.vertices)
    if (const float d = plane.signed_distance(v.position); std::fabs(d - lift_m) < 1e-4f)
      saw_front = true;
    else if (std::fabs(d + lift_m) < 1e-4f)
      saw_back = true;
    else
      FAIL() << "vertex not at +/- lift: " << d;
  EXPECT_TRUE(saw_front);
  EXPECT_TRUE(saw_back);
}

TEST(RenderOverlay, OverlayLiftedPolygonsZeroIsIdentityAndNonZeroIsBothSides)
{
  qt::Convex_polygon square;
  square.vertices = {glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 0.0f),
                     glm::vec3(0.0f, 1.0f, 0.0f)};
  square.color    = glm::vec3(0.2f, 0.8f, 1.0f);
  const glm::vec3 n(0.0f, 0.0f, 1.0f);

  const std::vector<qt::Convex_polygon> flat = overlay_lifted_polygons(square, n, 0.0f);
  ASSERT_EQ(flat.size(), 1u);
  EXPECT_EQ(flat[0].vertices, square.vertices);

  const float                       lift_m = 0.01f;
  const std::vector<qt::Convex_polygon> both   = overlay_lifted_polygons(square, n, lift_m);
  ASSERT_EQ(both.size(), 2u);
  for (size_t i = 0; i < square.vertices.size(); ++i)
  {
    EXPECT_NEAR(glm::length(both[0].vertices[i] - (square.vertices[i] + n * lift_m)), 0.0f, 1e-6f);
    EXPECT_NEAR(glm::length(both[1].vertices[i] - (square.vertices[i] - n * lift_m)), 0.0f, 1e-6f);
  }
}

namespace
{
// A 4 m x 2 m wall in the plane x = 1. Seen from the -X side (+Y to the right) the corners run counterclockwise, so
// the normal points to -X.
qt::Convex_polygon wall_()
{
  qt::Convex_polygon polygon;
  polygon.vertices = {glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 2.0f), glm::vec3(1.0f, 4.0f, 2.0f),
                      glm::vec3(1.0f, 4.0f, 0.0f)};
  return polygon;
}
} // namespace

TEST(RenderOverlay, FaceOverlayIsThePolygonLiftedAlongItsNormal)
{
  const qt::Convex_polygon wall = wall_();
  ASSERT_NEAR(wall.normal().x, -1.0f, 1e-6f);

  const qt::Mesh mesh = face_overlay_mesh(wall, 0.01f, glm::vec3(1.0f, 0.0f, 1.0f));
  EXPECT_EQ(mesh.vertices.size(), 4u);
  EXPECT_EQ(mesh.triangle_indices.size(), 6u);
  for (const qt::Vertex& v : mesh.vertices)
  {
    EXPECT_NEAR(v.position.x, 1.0f - 0.01f, 1e-6f) << "lifted toward the front, which is -X";
    EXPECT_EQ(v.color, glm::vec3(1.0f, 0.0f, 1.0f));
  }
}

TEST(RenderOverlay, FaceOverlayIsEmptyForADegeneratePolygon)
{
  qt::Convex_polygon line;
  line.vertices = {glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f)};
  EXPECT_TRUE(face_overlay_mesh(line, 0.01f, glm::vec3(1.0f)).triangle_indices.empty());
  EXPECT_TRUE(face_outline_mesh(line, 0.1f, 0.01f, glm::vec3(1.0f)).triangle_indices.empty());
}


TEST(RenderOverlay, PortalWireMeshEncodesEachEdgeAsAScreenQuad)
{
  const qt::Mesh mesh = portal_wire_mesh(wall_(), 0.01f, glm::vec3(0.15f, 0.95f, 0.28f));
  ASSERT_EQ(mesh.vertices.size(), 16u);
  ASSERT_EQ(mesh.triangle_indices.size(), 24u);
  EXPECT_EQ(mesh.vertices[0].position, mesh.vertices[1].position);
  EXPECT_EQ(mesh.vertices[0].normal, mesh.vertices[2].position);
  EXPECT_EQ(mesh.vertices[2].normal, mesh.vertices[0].position);
}

TEST(RenderOverlay, FaceOutlineStaysInsideThePolygon)
{
  const qt::Mesh mesh = face_outline_mesh(wall_(), 0.1f, 0.01f, glm::vec3(1.0f));
  ASSERT_FALSE(mesh.triangle_indices.empty());
  const float tol = 1e-5f;
  for (const qt::Vertex& v : mesh.vertices)
  {
    EXPECT_NEAR(v.position.x, 0.99f, tol);
    EXPECT_GE(v.position.y, -tol);
    EXPECT_LE(v.position.y, 4.0f + tol);
    EXPECT_GE(v.position.z, -tol);
    EXPECT_LE(v.position.z, 2.0f + tol);
  }
}

TEST(RenderOverlay, FaceOutlineBandHasTheRequestedWidth)
{
  const qt::Mesh mesh = face_outline_mesh(wall_(), 0.1f, 0.01f, glm::vec3(1.0f));
  ASSERT_EQ(mesh.vertices.size(), 8u);

  // Vertices 0-3 are the corners; 4-7 are the inset corners, 0.1 m in from both neighbouring edges.
  const float expected_y[4] = {0.1f, 0.1f, 3.9f, 3.9f};
  const float expected_z[4] = {0.1f, 1.9f, 1.9f, 0.1f};
  for (size_t i = 0; i < 4; ++i)
  {
    EXPECT_NEAR(mesh.vertices[4 + i].position.y, expected_y[i], 1e-5f) << "corner " << i;
    EXPECT_NEAR(mesh.vertices[4 + i].position.z, expected_z[i], 1e-5f) << "corner " << i;
  }
  EXPECT_EQ(mesh.triangle_indices.size(), 24u) << "four edges, two triangles each";
}

TEST(RenderOverlay, FaceOutlineTrianglesFaceTheNormal)
{
  const qt::Convex_polygon wall = wall_();
  const qt::Mesh           mesh = face_outline_mesh(wall, 0.1f, 0.01f, glm::vec3(1.0f));
  for (size_t t = 0; t + 2 < mesh.triangle_indices.size(); t += 3)
  {
    const glm::vec3 a = mesh.vertices[mesh.triangle_indices[t]].position;
    const glm::vec3 b = mesh.vertices[mesh.triangle_indices[t + 1]].position;
    const glm::vec3 c = mesh.vertices[mesh.triangle_indices[t + 2]].position;
    EXPECT_GT(glm::dot(glm::cross(b - a, c - a), wall.normal()), 0.0f) << "triangle " << t / 3;
  }
}

TEST(RenderOverlay, FaceOutlineWidthIsCappedOnASmallFace)
{
  // A 0.2 m square: a 1 m band would run far outside it. The cap keeps every inset corner inside.
  qt::Convex_polygon small;
  small.vertices  = {glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.2f), glm::vec3(1.0f, 0.2f, 0.2f),
                     glm::vec3(1.0f, 0.2f, 0.0f)};
  const qt::Mesh mesh = face_outline_mesh(small, 1.0f, 0.0f, glm::vec3(1.0f));
  ASSERT_EQ(mesh.vertices.size(), 8u);
  for (size_t i = 4; i < 8; ++i)
  {
    EXPECT_GT(mesh.vertices[i].position.y, 0.0f);
    EXPECT_LT(mesh.vertices[i].position.y, 0.2f);
    EXPECT_GT(mesh.vertices[i].position.z, 0.0f);
    EXPECT_LT(mesh.vertices[i].position.z, 0.2f);
  }
}

TEST(RenderOverlay, RegionOutlineSkipsSharedEdgesBetweenCoplanarFaces)
{
  qt::Convex_polygon left;
  left.color    = glm::vec3(1.0f);
  left.vertices = {{0.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 0.0f}, {0.0f, 2.0f, 0.0f}};
  qt::Convex_polygon right = left;
  right.vertices       = {{2.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f}, {4.0f, 2.0f, 0.0f}, {2.0f, 2.0f, 0.0f}};
  const size_t per_face_tris = face_outline_mesh(left, 0.1f, 0.01f, glm::vec3(1.0f)).triangle_indices.size();
  const qt::Mesh   region        = region_outline_mesh({left, right}, 0.1f, 0.01f, glm::vec3(1.0f));
  EXPECT_LT(region.triangle_indices.size(), 2 * per_face_tris);
}

TEST(RenderOverlay, FaceOutlineIgnoresARepeatedVertex)
{
  qt::Convex_polygon doubled = wall_();
  doubled.vertices.insert(doubled.vertices.begin() + 2, doubled.vertices[1]);
  const qt::Mesh clean = face_outline_mesh(wall_(), 0.1f, 0.01f, glm::vec3(1.0f));
  const qt::Mesh mesh  = face_outline_mesh(doubled, 0.1f, 0.01f, glm::vec3(1.0f));
  EXPECT_EQ(mesh.vertices.size(), clean.vertices.size());
  EXPECT_EQ(mesh.triangle_indices.size(), clean.triangle_indices.size());
}

TEST(RenderOverlay, OutlineWidthGrowsWithDistanceWithinLimits)
{
  EXPECT_LE(outline_width_m(0.0f), outline_width_m(5.0f));
  EXPECT_LT(outline_width_m(5.0f), outline_width_m(20.0f));
  EXPECT_FLOAT_EQ(outline_width_m(0.0f), outline_width_m(0.01f)) << "a floor, so the outline never vanishes up close";
  EXPECT_FLOAT_EQ(outline_width_m(1000.0f), outline_width_m(2000.0f)) << "a ceiling, so it never swallows a face";
}

TEST(RenderOverlay, HairlineWidthIsAboutTwoPixelsAndHasAMillimeterFloor)
{
  EXPECT_LE(hairline_width_m(0.0f), hairline_width_m(5.0f));
  EXPECT_LT(hairline_width_m(5.0f), hairline_width_m(8.0f));
  EXPECT_FLOAT_EQ(hairline_width_m(0.0f), hairline_width_m(0.1f)) << "a 1 mm floor, so a close edge stays visible";
  EXPECT_FLOAT_EQ(hairline_width_m(100.0f), hairline_width_m(200.0f)) << "a ceiling, so a distant orbit stays thin";
  EXPECT_NEAR(hairline_width_m(5.0f), 0.01f, 1e-6f);
  EXPECT_NEAR(hairline_width_m(5.0f, 2.5f), 0.025f, 1e-6f);
  EXPECT_FLOAT_EQ(hairline_width_m(5.0f, 0.0f), 0.0f);
}

TEST(RenderOverlay, EveryTreePolygonHasAnOutlineOnItsOwnPlane)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node(qt::build_test_world());
  for (size_t i = 0; i < tree.polygons.size(); ++i)
  {
    const qt::Convex_polygon& polygon = tree.polygons[i];
    const qt::Plane           plane   = qt::plane_from_point_normal(polygon.vertices[0], polygon.normal());
    const qt::Mesh            mesh    = face_outline_mesh(polygon, 0.05f, 0.01f, glm::vec3(1.0f));
    ASSERT_FALSE(mesh.triangle_indices.empty()) << "polygon " << i;
    for (const qt::Vertex& v : mesh.vertices)
      EXPECT_NEAR(plane.signed_distance(v.position), 0.01f, 1e-4f) << "polygon " << i << " (lifted along the normal)";
  }
}

TEST(RenderOverlay, SolidCellOverlayHasFacesInsideWorldBox)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const qt::Aabb world_box = polygon_bounds(world);
  const glm::vec3 lo = world_box.lo;
  const glm::vec3 hi = world_box.hi;
  const qt::Bsp_tree tree = qt::compile_bsp_node(world);

  // First solid terminator link in the tree.
  int32_t parent  = -1;
  bool    is_back = false;
  for (size_t n = 0; n < tree.nodes.size() && parent < 0; ++n)
    if (const qt::Bsp_node& node = tree.nodes[n]; node.back == qt::c_child_solid)
    {
      parent  = static_cast<int32_t>(n);
      is_back = true;
    }
    else if (node.front == qt::c_child_solid)
    {
      parent  = static_cast<int32_t>(n);
      is_back = false;
    }
  ASSERT_GE(parent, 0);

  std::vector<qt::Bsp_path_step> path;
  ASSERT_TRUE(qt::bsp_path_to_terminator(tree, parent, is_back, path));
  const qt::Mesh mesh = solid_cell_overlay_mesh(tree, path, world_box, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f);
  ASSERT_FALSE(mesh.triangle_indices.empty());
  ASSERT_FALSE(mesh.vertices.empty());

  const float tol = 1e-3f;
  for (const qt::Vertex& v : mesh.vertices)
  {
    EXPECT_TRUE(glm::all(glm::greaterThanEqual(v.position, lo - tol)));
    EXPECT_TRUE(glm::all(glm::lessThanEqual(v.position, hi + tol)));
  }
  EXPECT_TRUE(solid_cell_overlay_mesh(tree, {}, world_box, glm::vec3(1.0f), 0.0f).triangle_indices.empty());
}

TEST(RenderOverlay, AabbOverlayHasSixFacesAndRejectsNonPositiveExtents)
{
  const glm::vec3 center(1.0f, 2.0f, 3.0f);
  const glm::vec3 half(0.25f, 0.25f, 0.25f);
  const qt::Mesh      mesh = aabb_overlay_mesh(qt::aabb_from_center_half(center, half), glm::vec3(0.2f, 0.9f, 0.3f));
  ASSERT_EQ(mesh.vertices.size(), 24u);
  ASSERT_EQ(mesh.triangle_indices.size(), 36u);

  const glm::vec3 lo  = center - half;
  const glm::vec3 hi  = center + half;
  const float     tol = 1e-5f;
  for (const qt::Vertex& v : mesh.vertices)
  {
    EXPECT_TRUE(glm::all(glm::greaterThanEqual(v.position, lo - tol)));
    EXPECT_TRUE(glm::all(glm::lessThanEqual(v.position, hi + tol)));
    EXPECT_EQ(v.color, glm::vec3(0.2f, 0.9f, 0.3f));
  }
  EXPECT_TRUE(aabb_overlay_mesh(qt::aabb_from_center_half(center, glm::vec3(0.0f)), glm::vec3(1.0f)).triangle_indices.empty());
  EXPECT_TRUE(aabb_overlay_mesh(qt::aabb_from_center_half(center, glm::vec3(-0.1f, 0.2f, 0.2f)), glm::vec3(1.0f)).triangle_indices.empty());
}

TEST(RenderOverlay, AabbOutlineHasEdgesAndRejectsNonPositiveExtents)
{
  const glm::vec3 center(1.0f, 2.0f, 3.0f);
  const glm::vec3 half(0.25f, 0.25f, 0.25f);
  const qt::Mesh      mesh = aabb_outline_mesh(qt::aabb_from_center_half(center, half), glm::vec3(1.0f), 0.02f);
  ASSERT_FALSE(mesh.triangle_indices.empty());
  EXPECT_TRUE(aabb_outline_mesh(qt::aabb_from_center_half(center, glm::vec3(0.0f)), glm::vec3(1.0f), 0.02f).triangle_indices.empty());
  EXPECT_TRUE(aabb_outline_mesh(qt::aabb_from_center_half(center, half), glm::vec3(1.0f), 0.0f).triangle_indices.empty());
}

TEST(RenderOverlay, FrustumOverlayHasClipCornersAndRejectsSingularMatrix)
{
  qt::Camera cam;
  cam.position         = glm::vec3(0.0f, 0.0f, 1.5f);
  cam.yaw_rad          = 0.0f;
  cam.pitch_rad        = 0.0f;
  cam.near_m           = 1.0f;
  cam.far_m            = 3.0f;
  cam.fov_y_deg        = 90.0f;
  const glm::mat4 vp   = cam.projection(1.0f) * cam.view();
  const qt::Mesh      mesh = frustum_overlay_mesh(vp, glm::vec3(0.2f, 0.8f, 1.0f));
  ASSERT_EQ(mesh.vertices.size(), 24u);
  ASSERT_EQ(mesh.triangle_indices.size(), 36u);
  ASSERT_FALSE(frustum_outline_mesh(vp, glm::vec3(1.0f), cam.position).triangle_indices.empty());

  const float corners[8][3] = {
      {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f},
      {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, 1.0f},
  };

  for (const float* c : corners)
  {
    bool found = false;
    for (const qt::Vertex& v : mesh.vertices)
    {
      const glm::vec4 clip = vp * glm::vec4(v.position, 1.0f);
      ASSERT_GT(std::fabs(clip.w), 1e-8f);
      const glm::vec3 ndc = glm::vec3(clip) / clip.w;
      if (glm::length(ndc - glm::vec3(c[0], c[1], c[2])) < 0.05f)
      {
        found = true;
        break;
      }
    }
    EXPECT_TRUE(found) << "missing clip corner " << c[0] << " " << c[1] << " " << c[2];
  }
  EXPECT_TRUE(frustum_overlay_mesh(glm::mat4(0.0f), glm::vec3(1.0f)).triangle_indices.empty());
  EXPECT_TRUE(frustum_outline_mesh(glm::mat4(0.0f), glm::vec3(1.0f), glm::vec3(0.0f)).triangle_indices.empty());
}

TEST(RenderOverlay, ActivePortalOverlayKeepsPortalsOfDrawnLeaves)
{
  qt::Portal portal;
  portal.polygon.vertices = {glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 1.0f),
                             glm::vec3(0.0f, 0.0f, 1.0f)};
  portal.plane            = qt::plane_from_point_normal(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
  portal.leaf_a           = 0;
  portal.leaf_b           = 1;

  const glm::vec3 white(1.0f);
  const glm::vec3 eye(0.0f, 5.0f, 0.5f);
  const qt::Mesh      fill = active_portal_overlay_mesh({portal}, {1, 0}, glm::vec3(0.2f, 0.4f, 1.0f), 0.01f);
  ASSERT_FALSE(fill.triangle_indices.empty());
  EXPECT_TRUE(active_portal_overlay_mesh({portal}, {0, 0}, glm::vec3(1.0f), 0.01f).triangle_indices.empty());
  const qt::Mesh edges = active_portal_outline_mesh({portal}, {1, 0}, white, 0.01f, eye, 2.5f);
  ASSERT_FALSE(edges.triangle_indices.empty());
  bool saw_white = false;
  for (const qt::Vertex& v : edges.vertices)
  {
    if (v.color == white)
      saw_white = true;
  }
  EXPECT_TRUE(saw_white);
  EXPECT_TRUE(active_portal_outline_mesh({portal}, {0, 0}, white, 0.01f, eye, 2.5f).triangle_indices.empty());
}

TEST(RenderOverlay, ActivePortalOverlaySplitsColorsByViewConeWhenFrustumIsSet)
{
  qt::Portal in_view;
  in_view.polygon.vertices = {glm::vec3(3.0f, -0.5f, 1.0f), glm::vec3(3.0f, 0.5f, 1.0f), glm::vec3(3.0f, 0.5f, 2.0f),
                              glm::vec3(3.0f, -0.5f, 2.0f)};
  in_view.plane            = qt::plane_from_point_normal(glm::vec3(3.0f, 0.0f, 1.5f), glm::vec3(-1.0f, 0.0f, 0.0f));
  in_view.leaf_a           = 0;
  in_view.leaf_b           = 1;

  qt::Portal miss           = in_view;
  miss.polygon.vertices = {glm::vec3(-3.0f, -0.5f, 1.0f), glm::vec3(-3.0f, 0.5f, 1.0f), glm::vec3(-3.0f, 0.5f, 2.0f),
                           glm::vec3(-3.0f, -0.5f, 2.0f)};
  miss.plane            = qt::plane_from_point_normal(glm::vec3(-3.0f, 0.0f, 1.5f), glm::vec3(1.0f, 0.0f, 0.0f));

  qt::Camera cam;
  cam.position                                           = glm::vec3(0.0f, 0.0f, 1.5f);
  cam.yaw_rad                                            = 0.0f;
  cam.pitch_rad                                          = 0.0f;
  cam.near_m                                             = 0.5f;
  cam.far_m                                              = 50.0f;
  cam.fov_y_deg                                          = 90.0f;
  const std::array<qt::Plane, qt::c_frustum_plane_count> frustum = qt::frustum_planes(cam.projection(1.0f) * cam.view());

  const glm::vec3            hit(0.2f, 0.4f, 1.0f);
  const glm::vec3            miss_fill(1.0f, 0.55f, 0.15f);
  const glm::vec3            miss_edge(1.0f, 0.70f, 0.20f);
  const glm::vec3            eye(0.0f, 5.0f, 0.5f);
  const std::vector<uint8_t> drawn = {1, 0};

  const qt::Mesh unsplit = active_portal_overlay_mesh({in_view, miss}, drawn, hit, 0.0f);
  ASSERT_FALSE(unsplit.triangle_indices.empty());
  for (const qt::Vertex& v : unsplit.vertices)
    EXPECT_EQ(v.color, hit);

  const qt::Mesh split_fill = active_portal_overlay_mesh({in_view, miss}, drawn, hit, 0.0f, &frustum, miss_fill);
  bool       saw_hit    = false;
  bool       saw_miss   = false;
  for (const qt::Vertex& v : split_fill.vertices)
  {
    if (v.color == hit)
      saw_hit = true;

    if (v.color == miss_fill)
      saw_miss = true;
  }
  EXPECT_TRUE(saw_hit);
  EXPECT_TRUE(saw_miss);

  const qt::Mesh split_edges =
      active_portal_outline_mesh({in_view, miss}, drawn, glm::vec3(1.0f), 0.0f, eye, 2.5f, &frustum, miss_edge);
  saw_hit  = false;
  saw_miss = false;
  for (const qt::Vertex& v : split_edges.vertices)
  {
    if (v.color == glm::vec3(1.0f))
      saw_hit = true;

    if (v.color == miss_edge)
      saw_miss = true;
  }
  EXPECT_TRUE(saw_hit);
  EXPECT_TRUE(saw_miss);

  qt::Portal close           = in_view;
  close.polygon.vertices = {glm::vec3(0.2f, -0.05f, 1.45f), glm::vec3(0.2f, 0.05f, 1.45f), glm::vec3(0.2f, 0.05f, 1.55f),
                            glm::vec3(0.2f, -0.05f, 1.55f)};
  close.plane            = qt::plane_from_point_normal(glm::vec3(0.2f, 0.0f, 1.5f), glm::vec3(-1.0f, 0.0f, 0.0f));
  const qt::Mesh close_fill  = active_portal_overlay_mesh({close}, drawn, hit, 0.0f, &frustum, miss_fill);
  ASSERT_FALSE(close_fill.vertices.empty());
  for (const qt::Vertex& v : close_fill.vertices)
    EXPECT_EQ(v.color, hit);
}

TEST(RenderOverlay, HiddenLeafOutlineIsEmptyWhenPixelsAreZero)
{
  qt::Convex_polygon poly;
  poly.vertices = {glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f)};
  EXPECT_TRUE(hidden_leaf_outline_mesh({poly}, glm::vec3(0.0f, 0.0f, 5.0f), 0.0f, glm::vec3(1.0f), 0.0f)
                  .triangle_indices.empty());
}

TEST(RenderOverlay, HiddenLeafOutlineHasTrianglesAndColor)
{
  qt::Convex_polygon poly;
  poly.vertices     = {glm::vec3(0.0f), glm::vec3(2.0f, 0.0f, 0.0f), glm::vec3(0.0f, 2.0f, 0.0f)};
  const glm::vec3 c = glm::vec3(1.0f, 0.2f, 0.1f);
  const qt::Mesh      mesh =
      hidden_leaf_outline_mesh({poly}, glm::vec3(0.0f, 0.0f, 5.0f), 2.0f, c, 0.0f);
  EXPECT_FALSE(mesh.triangle_indices.empty());
  for (const qt::Vertex& v : mesh.vertices)
    EXPECT_EQ(v.color, c);
}
