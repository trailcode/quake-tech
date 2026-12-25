#include <world/test.h> // lesson 02

#include <geom/mesh.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <cmath>

namespace
{
struct Box
{
  glm::vec3 lo;
  glm::vec3 hi;
  bool      contains(const glm::vec3& p) const
  {
    return p.x >= lo.x && p.x <= hi.x && p.y >= lo.y && p.y <= hi.y && p.z >= lo.z && p.z <= hi.z;
  }
};

const Box c_room_a{{0.0f, 0.0f, 0.0f}, {6.0f, 6.0f, 3.0f}};
const Box c_room_b{{6.0f + qt::c_wall_thickness_m, 0.0f, 0.0f}, {12.0f + qt::c_wall_thickness_m, 6.0f, 3.0f}};
const Box c_door{{6.0f, 2.5f, 0.0f}, {6.0f + qt::c_wall_thickness_m, 3.5f, 2.2f}};

glm::vec3 centroid(const qt::Convex_polygon& p)
{
  glm::vec3 c(0.0f);
  for (const glm::vec3& v : p.vertices)
    c += v;
  return c / static_cast<float>(p.vertices.size());
}
} // namespace

TEST(WorldTest, PolygonAndTriangleCounts)
{
  const std::vector<qt::Convex_polygon> rooms = qt::build_two_room_doorway_world();
  EXPECT_EQ(rooms.size(), 20u);

  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  EXPECT_EQ(world.size(), 32u); // 20 room/door faces + 2 pillars * 6 faces

  const qt::Mesh mesh = qt::build_mesh(world);
  EXPECT_EQ(mesh.triangle_indices.size() / 3, 64u);

  const std::vector<qt::Convex_polygon> hub = qt::build_four_room_hub_world();
  EXPECT_EQ(hub.size(), 62u);
}

TEST(WorldTest, PillarsAreClosedYawedSolidBoxes)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  ASSERT_EQ(world.size(), 32u);

  // Last 12 polygons are two boxes of 6 faces each. Opposite faces of a box have opposite normals.
  for (size_t box = 0; box < 2; ++box)
  {
    const size_t          base   = 20 + box * 6;
    const qt::Convex_polygon& bottom = world[base + 0];
    const qt::Convex_polygon& top    = world[base + 1];
    EXPECT_NEAR(glm::dot(bottom.normal(), top.normal()), -1.0f, 1e-5f) << "box " << box << " top/bottom";
    EXPECT_NEAR(glm::dot(world[base + 2].normal(), world[base + 3].normal()), -1.0f, 1e-5f) << "box " << box << " Y";
    EXPECT_NEAR(glm::dot(world[base + 4].normal(), world[base + 5].normal()), -1.0f, 1e-5f) << "box " << box << " X";
    // Vertical side faces are yawed: not axis-aligned.
    const glm::vec3 n = world[base + 2].normal();
    EXPECT_GT(std::fabs(n.x * n.y), 0.05f) << "box " << box << " side should be angled";
  }
}

TEST(WorldTest, EveryNormalPointsIntoEmptySpace)
{
  // Step a small distance along each normal from the face centroid. The point must land in empty
  // space (a room cavity, the doorway, or outside a pillar but still in room B).
  for (const qt::Convex_polygon& poly : qt::build_test_world())
  {
    const glm::vec3 probe   = centroid(poly) + 0.05f * poly.normal();
    const bool      in_empty = c_room_a.contains(probe) || c_room_b.contains(probe) || c_door.contains(probe);
    EXPECT_TRUE(in_empty) << "normal points out of empty at (" << probe.x << ", " << probe.y << ", " << probe.z << ")";
  }
}

TEST(WorldTest, SharedWallHasThickness)
{
  // Room A strips at x = 6 (normal -X) and room B strips at x = 6.25 (normal +X).
  int facing_a = 0;
  int facing_b = 0;
  for (const qt::Convex_polygon& poly : qt::build_two_room_doorway_world())
  {
    const glm::vec3 n = poly.normal();
    const glm::vec3 c = centroid(poly);
    if (std::abs(n.x) < 0.5f)
      continue;

    if (std::abs(c.x - 6.0f) < 1e-4f && n.x < 0.0f)
      ++facing_a;

    if (std::abs(c.x - (6.0f + qt::c_wall_thickness_m)) < 1e-4f && n.x > 0.0f)
      ++facing_b;
  }
  EXPECT_EQ(facing_a, 3);
  EXPECT_EQ(facing_b, 3);
}
