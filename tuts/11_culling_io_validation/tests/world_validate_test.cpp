#include "bsp_compile_leaf.h"
#include <geom/polygon.h> // lesson 02
#include "render_overlay.h"
#include <world/test.h> // lesson 02
#include "world_validate.h"

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <vector>

namespace
{
void add_quad_(std::vector<qt::Convex_polygon>& out, const glm::vec3& p0, const glm::vec3& a, const glm::vec3& b)
{
  qt::Convex_polygon poly;
  poly.vertices = {p0, p0 + a, p0 + a + b, p0 + b};
  poly.color    = glm::vec3(0.7f);
  out.push_back(poly);
}

// Hollow axis-aligned room: six inward faces, empty inside, solid outside.
std::vector<qt::Convex_polygon> sealed_room_(float x0, float x1, float y0, float y1, float z0, float z1)
{
  const float dx = x1 - x0;
  const float dy = y1 - y0;
  const float dz = z1 - z0;
  std::vector<qt::Convex_polygon> out;
  add_quad_(out, {x0, y0, z0}, {dx, 0, 0}, {0, dy, 0}); // floor +Z
  add_quad_(out, {x0, y0, z1}, {0, dy, 0}, {dx, 0, 0}); // ceil -Z
  add_quad_(out, {x0, y0, z0}, {0, 0, dz}, {dx, 0, 0}); // y0 +Y
  add_quad_(out, {x0, y1, z0}, {dx, 0, 0}, {0, 0, dz}); // y1 -Y
  add_quad_(out, {x0, y0, z0}, {0, dy, 0}, {0, 0, dz}); // x0 +X
  add_quad_(out, {x1, y0, z0}, {0, 0, dz}, {0, dy, 0}); // x1 -X
  return out;
}
} // namespace

TEST(Validate, FourRoomHubIsSealedAndLegal)
{
  const std::vector<qt::Convex_polygon> world = qt::build_four_room_hub_world();
  const qt::Bsp_leaf_tree               tree  = compile_bsp_leaf(world);
  glm::vec3                         lo;
  glm::vec3                         hi;
  polygon_bounds(world, lo, hi);
  const World_check check = validate_compiled_world(tree, lo, hi);
  EXPECT_TRUE(check.ok) << check.message;
}

TEST(Validate, OpenBoxIsUnsealedAndNamesAPoint)
{
  std::vector<qt::Convex_polygon> world = sealed_room_(0.0f, 4.0f, 0.0f, 4.0f, 0.0f, 3.0f);
  world.pop_back(); // drop the +X outer wall
  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world);
  glm::vec3           lo;
  glm::vec3           hi;
  polygon_bounds(world, lo, hi);
  const World_check check = validate_world_sealed(tree, lo, hi);
  EXPECT_FALSE(check.ok);
  EXPECT_NE(check.message.find("unsealed"), std::string::npos);
  EXPECT_NE(check.message.find("at ("), std::string::npos);
}

TEST(Validate, ZeroThicknessWallIsIllegal)
{
  std::vector<qt::Convex_polygon> world = sealed_room_(0.0f, 4.0f, 0.0f, 4.0f, 0.0f, 3.0f);
  // Two opposite faces on the same plane: empty on both sides (no solid thickness).
  add_quad_(world, {2.0f, 0.5f, 0.5f}, {0, 3.0f, 0}, {0, 0, 2.0f}); // +X
  add_quad_(world, {2.0f, 0.5f, 0.5f}, {0, 0, 2.0f}, {0, 3.0f, 0}); // -X
  const qt::Bsp_leaf_tree tree = compile_bsp_leaf(world);
  glm::vec3           lo;
  glm::vec3           hi;
  polygon_bounds(world, lo, hi);
  const World_check sealed = validate_world_sealed(tree, lo, hi);
  ASSERT_TRUE(sealed.ok) << sealed.message;
  const World_check faces = validate_world_faces(tree);
  EXPECT_FALSE(faces.ok);
  EXPECT_NE(faces.message.find("illegal"), std::string::npos);
  EXPECT_NE(faces.message.find("empty"), std::string::npos);
}
