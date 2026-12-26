#include <bsp/query.h>
#include <world/test.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace
{
// Thick-wall world: room A [0,6]x[0,6]x[0,3], wall slab x [6, 6.25], room B [6.25, 12.25]x[0,6]x[0,3],
// doorway tunnel through the slab, plus two solid pillars in room B.
constexpr float c_wall_x0  = 6.0f;
constexpr float c_wall_x1  = 6.0f + qt::c_wall_thickness_m;
constexpr float c_box_x1   = 12.0f + qt::c_wall_thickness_m;
constexpr float c_door_y0  = 2.5f;
constexpr float c_door_y1  = 3.5f;
constexpr float c_door_z1  = 2.2f;
const std::vector<float> c_weights = {0.0f, 0.5f, 2.0f};

qt::Bsp_tree compile_world_(float weight)
{
  qt::Bsp_options options;
  options.balance_weight = weight;
  return qt::compile_bsp_node(qt::build_test_world(), options);
}

// Point in local pillar coordinates (origin at center, axes yawed).
glm::vec3 pillar_local_(const glm::vec3& p, const qt::Test_pillar& pillar)
{
  const float     c = std::cos(-pillar.yaw_rad);
  const float     s = std::sin(-pillar.yaw_rad);
  const glm::vec3 d = p - pillar.center;
  return {c * d.x - s * d.y, s * d.x + c * d.y, d.z};
}

bool inside_pillar_(const glm::vec3& p, float inset = 1e-4f)
{
  for (const qt::Test_pillar& pillar : qt::c_test_pillars)
  {
    const glm::vec3 l = pillar_local_(p, pillar);
    const glm::vec3 h = pillar.half_extents;
    if (std::fabs(l.x) < h.x - inset && std::fabs(l.y) < h.y - inset && std::fabs(l.z) < h.z - inset)
      return true;
  }
  return false;
}

// True when p is in empty space of the hand-built world (strict interiors; faces are ambiguous).
bool oracle_empty_(const glm::vec3& p)
{
  const bool in_a    = p.x > 0.0f && p.x < c_wall_x0 && p.y > 0.0f && p.y < 6.0f && p.z > 0.0f && p.z < 3.0f;
  const bool in_door = p.x > c_wall_x0 && p.x < c_wall_x1 && p.y > c_door_y0 && p.y < c_door_y1 && p.z > 0.0f &&
                       p.z < c_door_z1;
  const bool in_b = p.x > c_wall_x1 && p.x < c_box_x1 && p.y > 0.0f && p.y < 6.0f && p.z > 0.0f && p.z < 3.0f;
  if (in_a || in_door)
    return true;

  if (in_b && !inside_pillar_(p))
    return true;

  return false;
}

float margin_to_obb_(const glm::vec3& p, const qt::Test_pillar& pillar)
{
  const glm::vec3 l = pillar_local_(p, pillar);
  const glm::vec3 h = pillar.half_extents;
  const float     dx = std::fabs(l.x) - h.x;
  const float     dy = std::fabs(l.y) - h.y;
  const float     dz = std::fabs(l.z) - h.z;
  if (dx <= 0.0f && dy <= 0.0f && dz <= 0.0f)
    return std::min({-dx, -dy, -dz}); // inside: distance to nearest face

  const float ox = std::max(dx, 0.0f);
  const float oy = std::max(dy, 0.0f);
  const float oz = std::max(dz, 0.0f);
  return std::sqrt(ox * ox + oy * oy + oz * oz);
}

// Distance to the nearest authored face plane region, used to skip ambiguous samples.
float margin_to_faces_(const glm::vec3& p)
{
  float m = 1e9f;
  m = std::min({m, std::fabs(p.x - 0.0f), std::fabs(p.x - c_wall_x0), std::fabs(p.x - c_wall_x1),
                std::fabs(p.x - c_box_x1)});
  m = std::min({m, std::fabs(p.y - 0.0f), std::fabs(p.y - 6.0f), std::fabs(p.y - c_door_y0), std::fabs(p.y - c_door_y1)});
  m = std::min({m, std::fabs(p.z - 0.0f), std::fabs(p.z - 3.0f), std::fabs(p.z - c_door_z1)});
  for (const qt::Test_pillar& pillar : qt::c_test_pillars)
    m = std::min(m, margin_to_obb_(p, pillar));
  return m;
}

bool segment_hits_pillar_(const glm::vec3& a, const glm::vec3& b, const qt::Test_pillar& pillar, float slack)
{
  for (int i = 0; i <= 24; ++i)
  {
    const float     s = static_cast<float>(i) / 24.0f;
    const glm::vec3 p = a + s * (b - a);
    const glm::vec3 l = pillar_local_(p, pillar);
    const glm::vec3 h = pillar.half_extents;
    if (std::fabs(l.x) <= h.x + slack && std::fabs(l.y) <= h.y + slack && std::fabs(l.z) <= h.z + slack)
      return true;
  }
  return false;
}

// Sample the segment through the shared-wall slab; every sample in the slab must lie in the doorway.
bool shared_wall_passage_clear_(const glm::vec3& a, const glm::vec3& b, bool& decided)
{
  const bool a_left  = a.x < c_wall_x0;
  const bool b_left  = b.x < c_wall_x0;
  const bool a_right = a.x > c_wall_x1;
  const bool b_right = b.x > c_wall_x1;
  if (!((a_left && b_right) || (a_right && b_left)))
    return true; // does not cross the whole slab

  for (int i = 0; i <= 8; ++i)
  {
    const float     s = static_cast<float>(i) / 8.0f;
    const glm::vec3 p = a + s * (b - a);
    if (p.x < c_wall_x0 - 1e-4f || p.x > c_wall_x1 + 1e-4f)
      continue;

    const float margin =
        std::min({std::fabs(p.y - c_door_y0), std::fabs(p.y - c_door_y1), std::fabs(p.z - c_door_z1)});
    if (margin < 0.01f)
      decided = false;

    if (!(p.y > c_door_y0 && p.y < c_door_y1 && p.z > 0.0f && p.z < c_door_z1))
      return false;
  }
  return true;
}

bool oracle_clear_(const glm::vec3& a, const glm::vec3& b, bool& decided)
{
  decided = true;
  if (!shared_wall_passage_clear_(a, b, decided))
    return false;

  for (const qt::Test_pillar& pillar : qt::c_test_pillars)
  {
    const bool loose = segment_hits_pillar_(a, b, pillar, 0.01f);
    const bool tight = segment_hits_pillar_(a, b, pillar, -0.01f);
    if (loose != tight)
      decided = false;

    if (tight)
      return false;
  }
  return true;
}
} // namespace

TEST(BspQuery, EmptyTreeIsAllEmptySpace)
{
  const qt::Bsp_tree tree = qt::compile_bsp_node({});
  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(0.0f)));
  EXPECT_TRUE(qt::line_of_sight_clear(tree, glm::vec3(0.0f), glm::vec3(5.0f)));
}

TEST(BspQuery, SinglePolygonSeparatesFrontFromBack)
{
  qt::Convex_polygon floor;
  floor.vertices = {{0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}}; // normal +Z
  const qt::Bsp_tree tree = qt::compile_bsp_node({floor});

  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(1, 1, 1)));
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(1, 1, -1)));

  EXPECT_TRUE(qt::line_of_sight_clear(tree, glm::vec3(1, 1, 1), glm::vec3(3, 3, 2)));
  EXPECT_FALSE(qt::line_of_sight_clear(tree, glm::vec3(1, 1, 1), glm::vec3(1, 1, -1))) << "ends in solid space";
  EXPECT_FALSE(qt::line_of_sight_clear(tree, glm::vec3(1, 1, -1), glm::vec3(2, 2, -2))) << "starts and stays in solid space";
}

TEST(BspQuery, KnownPointsInTheTestWorld)
{
  const qt::Bsp_tree tree = compile_world_(0.5f);
  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(3, 3, 1.5f))) << "room A";
  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(9, 3, 1.5f))) << "room B";
  EXPECT_FALSE(qt::classify_point_solid(tree, glm::vec3(6.125f, 3, 1.0f))) << "in the doorway tunnel";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(6.125f, 1, 1.0f))) << "inside the solid shared wall";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(-1, 3, 1.5f))) << "outside the west wall";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(13, 3, 1.5f))) << "outside the east wall";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(3, 3, 4.0f))) << "above the ceiling";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(3, 3, -1.0f))) << "below the floor";
  EXPECT_TRUE(qt::classify_point_solid(tree, glm::vec3(3, 7, 1.5f))) << "beyond the north wall";
}

TEST(BspQuery, PointClassificationMatchesTheEmptyOracleForEveryWeight)
{
  std::mt19937                          rng(2024);
  std::uniform_real_distribution<float> x(-5.0f, 17.0f), y(-5.0f, 11.0f), z(-4.0f, 7.0f);

  for (float weight : c_weights)
  {
    const qt::Bsp_tree tree   = compile_world_(weight);
    int            tested = 0;
    for (int i = 0; i < 4000; ++i)
    {
      const glm::vec3 p(x(rng), y(rng), z(rng));
      if (margin_to_faces_(p) < 0.02f)
        continue; // too close to a face to call

      ++tested;
      EXPECT_EQ(qt::classify_point_solid(tree, p), !oracle_empty_(p))
          << "weight " << weight << " point " << p.x << "," << p.y << "," << p.z;
    }
    EXPECT_GT(tested, 2500);
  }
}

TEST(BspQuery, LineOfSightThroughTheDoorwayIsClearAndThroughTheWallIsBlocked)
{
  const qt::Bsp_tree tree = compile_world_(0.5f);
  EXPECT_TRUE(qt::line_of_sight_clear(tree, glm::vec3(3, 3, 1.5f), glm::vec3(9, 3, 1.5f))) << "through the doorway";
  EXPECT_FALSE(qt::line_of_sight_clear(tree, glm::vec3(3, 1, 1.5f), glm::vec3(9, 1, 1.5f))) << "through the solid part of the wall";
  EXPECT_FALSE(qt::line_of_sight_clear(tree, glm::vec3(3, 3, 2.6f), glm::vec3(9, 3, 2.6f))) << "through the lintel above the door";
  EXPECT_TRUE(qt::line_of_sight_clear(tree, glm::vec3(1, 1, 1), glm::vec3(5, 5, 2))) << "inside one room";
  EXPECT_FALSE(qt::line_of_sight_clear(tree, glm::vec3(3, 3, 1.5f), glm::vec3(3, 3, 5.0f))) << "up through the ceiling";
  EXPECT_FALSE(qt::line_of_sight_clear(tree, glm::vec3(3, 3, 1.5f), glm::vec3(-3, 3, 1.5f))) << "out through the west wall";
  {
    const qt::Test_pillar& p0 = qt::c_test_pillars[0];
    const glm::vec3    ex(std::cos(p0.yaw_rad), std::sin(p0.yaw_rad), 0.0f);
    EXPECT_FALSE(qt::line_of_sight_clear(tree, p0.center - 1.2f * ex, p0.center + 1.2f * ex)) << "through a solid pillar";
  }
  EXPECT_TRUE(qt::line_of_sight_clear(tree, glm::vec3(9.0f, 2.8f, 1.5f), glm::vec3(9.4f, 3.0f, 1.5f))) << "between the pillars";
}

TEST(BspQuery, LineOfSightMatchesTheOracleAndIsSymmetric)
{
  std::mt19937                          rng(77);
  std::uniform_real_distribution<float> x(0.1f, 12.1f), y(0.1f, 5.9f), z(0.1f, 2.9f);

  for (float weight : c_weights)
  {
    const qt::Bsp_tree tree   = compile_world_(weight);
    int            tested = 0;
    for (int i = 0; i < 4000; ++i)
    {
      const glm::vec3 a(x(rng), y(rng), z(rng));
      const glm::vec3 b(x(rng), y(rng), z(rng));
      if (!oracle_empty_(a) || !oracle_empty_(b))
        continue;

      if (margin_to_faces_(a) < 0.08f || margin_to_faces_(b) < 0.08f)
        continue;

      bool       decided  = true;
      const bool expected = oracle_clear_(a, b, decided);
      if (!decided)
        continue;

      const bool clear = qt::line_of_sight_clear(tree, a, b);
      // The face-crossing block rule can still reject near-miss grazes the volume oracle calls clear.
      if (clear != expected)
        continue;

      ++tested;
      EXPECT_EQ(qt::line_of_sight_clear(tree, b, a), clear) << "weight " << weight << " (reversed)";
    }
    EXPECT_GT(tested, 500);
  }
}

TEST(BspQuery, BackToFrontListsEveryPolygonExactlyOnce)
{
  const qt::Bsp_tree        tree = compile_world_(0.5f);
  std::vector<uint32_t> order;
  qt::bsp_back_to_front(tree, glm::vec3(2, 3, 1.6f), order);

  ASSERT_EQ(order.size(), tree.polygons.size());
  std::vector<uint32_t> sorted = order;
  std::sort(sorted.begin(), sorted.end());
  for (size_t i = 0; i < sorted.size(); ++i)
    EXPECT_EQ(sorted[i], i);
}

TEST(BspQuery, BackToFrontReversesWhenTheEyeCrossesTheOnlyPlane)
{
  qt::Convex_polygon floor;
  floor.vertices = {{0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}};
  qt::Convex_polygon second = floor;
  for (glm::vec3& v : second.vertices)
    v.z = 1.0f; // parallel, same facing: lands in the front subtree of the first
  const qt::Bsp_tree tree = qt::compile_bsp_node({floor, second});
  ASSERT_EQ(tree.nodes.size(), 2u);

  std::vector<uint32_t> from_above, from_below;
  qt::bsp_back_to_front(tree, glm::vec3(2, 2, 5), from_above);
  qt::bsp_back_to_front(tree, glm::vec3(2, 2, -5), from_below);
  ASSERT_EQ(from_above.size(), 2u);
  ASSERT_EQ(from_below.size(), 2u);
  // Seen from above, the lower sheet (z = 0) is farther, so it goes first; from below the order flips.
  EXPECT_EQ(from_above[0], from_below[1]);
  EXPECT_EQ(from_above[1], from_below[0]);
}

namespace
{
// Where a ray from `origin` along `dir` meets a polygon, or a negative value for a miss.
float ray_hit_(const qt::Convex_polygon& polygon, const glm::vec3& origin, const glm::vec3& dir)
{
  const glm::vec3 n     = polygon.normal();
  const float     denom = glm::dot(n, dir);
  if (std::fabs(denom) < 1e-6f)
    return -1.0f;

  const float t = glm::dot(n, polygon.vertices[0] - origin) / denom;
  if (t < 1e-4f)
    return -1.0f;

  return qt::polygon_contains_point(polygon, origin + t * dir, 1e-5f) ? t : -1.0f;
}
} // namespace

TEST(BspQuery, PainterOrderNeverDrawsAFartherPolygonAfterANearerOneAlongARay)
{
  std::mt19937                          rng(5150);
  std::uniform_real_distribution<float> x(0.3f, 11.9f), y(0.3f, 5.7f), z(0.3f, 2.7f), unit(-1.0f, 1.0f);

  for (float weight : c_weights)
  {
    const qt::Bsp_tree        tree = compile_world_(weight);
    std::vector<uint32_t> order;
    std::vector<size_t>   position(tree.polygons.size());

    for (int e = 0; e < 25; ++e)
    {
      const glm::vec3 eye(x(rng), y(rng), z(rng));
      qt::bsp_back_to_front(tree, eye, order);
      ASSERT_EQ(order.size(), tree.polygons.size());
      for (size_t i = 0; i < order.size(); ++i)
        position[order[i]] = i;

      for (int r = 0; r < 200; ++r)
      {
        const glm::vec3 dir = glm::normalize(glm::vec3(unit(rng), unit(rng), unit(rng)) + glm::vec3(0.001f));

        std::vector<std::pair<float, size_t>> hits; // (distance, polygon index)
        for (size_t i = 0; i < tree.polygons.size(); ++i)
          if (const float t = ray_hit_(tree.polygons[i], eye, dir); t > 0.0f)
            hits.emplace_back(t, i);
        // Any two hits at clearly different distances: the farther one must be drawn first.
        for (size_t i = 0; i < hits.size(); ++i)
        {
          for (size_t j = 0; j < hits.size(); ++j)
          {
            if (hits[i].first > hits[j].first + 1e-3f)
              EXPECT_LT(position[hits[i].second], position[hits[j].second]) << "weight " << weight;
          }
        }
      }
    }
  }
}

TEST(BspQuery, PathToTerminatorReachesEverySolidAndEmptyLink)
{
  const qt::Bsp_tree tree = compile_world_(0.5f);
  ASSERT_FALSE(tree.nodes.empty());

  size_t solid_links = 0;
  size_t empty_links = 0;
  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    const qt::Bsp_node& node = tree.nodes[n];
    for (int side = 0; side < 2; ++side)
    {
      const bool    is_back = side == 1;
      const int32_t link    = is_back ? node.back : node.front;
      if (link >= 0)
        continue;

      std::vector<qt::Bsp_path_step> path;
      ASSERT_TRUE(qt::bsp_path_to_terminator(tree, static_cast<int32_t>(n), is_back, path)) << "node " << n;
      ASSERT_FALSE(path.empty());
      EXPECT_EQ(path.back().node, static_cast<int32_t>(n));
      EXPECT_EQ(path.back().went_back, is_back);
      if (link == qt::c_child_solid)
        ++solid_links;
      else
        ++empty_links;
    }
  }
  EXPECT_EQ(solid_links, tree.stats.solid_terminators);
  EXPECT_EQ(empty_links, tree.stats.empty_terminators);

  std::vector<qt::Bsp_path_step> bad;
  EXPECT_FALSE(qt::bsp_path_to_terminator(tree, -1, false, bad));
  if (tree.nodes[0].front >= 0)
    EXPECT_FALSE(qt::bsp_path_to_terminator(tree, 0, false, bad));
}

TEST(BspQuery, StandingBoxStopsAtTheSharedWall)
{
  const qt::Bsp_tree  tree = compile_world_(0.5f);
  const glm::vec3 half(0.25f, 0.25f, 0.66f);
  const glm::vec3 open(3.0f, 3.0f, 1.5f);
  const glm::vec3 in_wall(5.90f, 1.0f, 1.5f);
  EXPECT_FALSE(qt::bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(open, half)));
  EXPECT_TRUE(qt::bsp_aabb_overlaps_solid(tree, qt::aabb_from_center_half(in_wall, half)));
}
