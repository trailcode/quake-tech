#include "bsp_compile_node.h"
#include <world/test.h> // lesson 02

#include <geom/mesh.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace
{
// Quad from p0 along u then v; its normal is normalize(cross(u, v)).
qt::Convex_polygon quad_(const glm::vec3& p0, const glm::vec3& u, const glm::vec3& v)
{
  qt::Convex_polygon polygon;
  polygon.vertices = {p0, p0 + u, p0 + u + v, p0 + v};
  return polygon;
}

float total_area_(const std::vector<qt::Convex_polygon>& polygons)
{
  float sum = 0.0f;
  for (const qt::Convex_polygon& polygon : polygons)
    sum += polygon.area();
  return sum;
}
} // namespace

TEST(BspCompileNode, ScoreIsSplitsPlusWeightedImbalance)
{
  EXPECT_FLOAT_EQ(score_splitter(0, 5, 5, 1.0f), 0.0f);
  EXPECT_FLOAT_EQ(score_splitter(2, 7, 3, 0.5f), 2.0f + 0.5f * 4.0f);
  EXPECT_FLOAT_EQ(score_splitter(2, 3, 7, 0.5f), 2.0f + 0.5f * 4.0f) << "imbalance must not depend on which side is bigger";
  EXPECT_FLOAT_EQ(score_splitter(3, 1, 9, 0.0f), 3.0f) << "weight 0 looks at splits only";
}

TEST(BspCompileNode, NoPolygonsGivesAnEmptyTree)
{
  const Bsp_tree tree = compile_bsp_node({});
  EXPECT_TRUE(tree.nodes.empty());
  EXPECT_EQ(tree.root, c_child_empty);
  std::string error;
  EXPECT_TRUE(validate_bsp(tree, error)) << error;
}

TEST(BspCompileNode, OnePolygonIsOneNodeWithEmptyFrontAndSolidBack)
{
  const Bsp_tree tree = compile_bsp_node({quad_({0, 0, 0}, {4, 0, 0}, {0, 4, 0})}); // normal +Z
  ASSERT_EQ(tree.nodes.size(), 1u);
  EXPECT_EQ(tree.root, 0);
  EXPECT_EQ(tree.nodes[0].front, c_child_empty);
  EXPECT_EQ(tree.nodes[0].back, c_child_solid);
  EXPECT_EQ(tree.nodes[0].polygon_count, 1u);
  EXPECT_EQ(tree.stats.max_depth, 1u);
  EXPECT_EQ(tree.stats.empty_terminators, 1u);
  EXPECT_EQ(tree.stats.solid_terminators, 1u);
  std::string error;
  EXPECT_TRUE(validate_bsp(tree, error)) << error;
}

TEST(BspCompileNode, CoplanarSameFacingPolygonsShareOneNode)
{
  const Bsp_tree tree = compile_bsp_node({quad_({0, 0, 0}, {1, 0, 0}, {0, 1, 0}), quad_({3, 0, 0}, {1, 0, 0}, {0, 1, 0})});
  ASSERT_EQ(tree.nodes.size(), 1u);
  EXPECT_EQ(tree.nodes[0].polygon_count, 2u);
}

TEST(BspCompileNode, CoplanarOppositeFacingPolygonGoesBehind)
{
  // Same footprint, opposite normals: the way two rooms share a thin wall.
  const qt::Convex_polygon up   = quad_({0, 0, 0}, {2, 0, 0}, {0, 2, 0}); // +Z
  const qt::Convex_polygon down = quad_({0, 0, 0}, {0, 2, 0}, {2, 0, 0}); // -Z
  const Bsp_tree       tree = compile_bsp_node({up, down});

  ASSERT_EQ(tree.nodes.size(), 2u);
  EXPECT_EQ(tree.nodes[0].polygon_count, 1u);
  EXPECT_GE(tree.nodes[0].back, 0) << "the opposite polygon becomes the back child";
  EXPECT_EQ(tree.nodes[0].front, c_child_empty);
  std::string error;
  EXPECT_TRUE(validate_bsp(tree, error)) << error;
}

TEST(BspCompileNode, SpanningPolygonIsSplitAndCounted)
{
  // A tall wall crossing the plane of a floor-like quad: one cut.
  const qt::Convex_polygon floor = quad_({-2, -2, 0}, {4, 0, 0}, {0, 4, 0});   // +Z at z = 0
  const qt::Convex_polygon wall  = quad_({0, -1, -1}, {0, 2, 0}, {0, 0, 2});   // x = 0, spans z -1..1
  Bsp_options          options;
  options.balance_weight = 0.0f;
  const Bsp_tree tree = compile_bsp_node({floor, wall}, options);

  std::string error;
  EXPECT_TRUE(validate_bsp(tree, error)) << error;
  EXPECT_EQ(tree.stats.polygons_in, 2u);
  EXPECT_EQ(tree.stats.split_count, 1u);
  EXPECT_EQ(tree.stats.polygons_out, 3u);
  EXPECT_NEAR(total_area_(tree.polygons), floor.area() + wall.area(), 1e-4f);
}

TEST(BspCompileNode, TestWorldTreeIsValidForEveryBalanceWeight)
{
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  const float                       input_area = total_area_(world);

  for (float weight : {0.0f, 0.25f, 0.5f, 1.0f, 4.0f})
  {
    Bsp_options options;
    options.balance_weight = weight;
    const Bsp_tree tree    = compile_bsp_node(world, options);

    std::string error;
    EXPECT_TRUE(validate_bsp(tree, error)) << "weight " << weight << ": " << error;
    EXPECT_EQ(tree.stats.polygons_in, world.size());
    EXPECT_EQ(tree.stats.polygons_out, world.size() + tree.stats.split_count) << "every cut adds exactly one polygon";
    EXPECT_NEAR(total_area_(tree.polygons), input_area, 1e-3f) << "splitting must not change the total area";
    EXPECT_GE(tree.stats.node_count, 1u);
    EXPECT_LE(tree.stats.max_depth, tree.stats.node_count);
  }
  // Yawed pillars make non-zero splits the usual case; weight 0 can still dodge cuts by ordering.
  {
    Bsp_options options;
    options.balance_weight = 0.5f;
    const Bsp_tree tree    = compile_bsp_node(world, options);
    EXPECT_GE(tree.stats.split_count, 1u) << "angled pillars cut room faces at weight 0.5";
  }
}

TEST(BspCompileNode, TestWorldStatsTrendWithBalanceWeight)
{
  // More balance weight -> shallower or equal depth and at least as many splits.
  const std::vector<qt::Convex_polygon> world = qt::build_test_world();
  size_t                            prev_depth  = 100000;
  size_t                            prev_splits = 0;
  for (float weight : {0.0f, 0.5f, 1.0f, 4.0f})
  {
    Bsp_options options;
    options.balance_weight = weight;
    const Bsp_tree tree    = compile_bsp_node(world, options);
    EXPECT_LE(tree.stats.max_depth, prev_depth) << "weight " << weight;
    EXPECT_GE(tree.stats.split_count, prev_splits) << "weight " << weight;
    prev_depth  = tree.stats.max_depth;
    prev_splits = tree.stats.split_count;
  }
  EXPECT_GE(prev_splits, 1u);
}

TEST(BspCompileNode, ChildLinksAccountForEveryTerminator)
{
  const Bsp_tree tree = compile_bsp_node(qt::build_test_world());
  // A tree with N nodes has 2N child links; N - 1 of them point at nodes, the rest are terminators.
  EXPECT_EQ(tree.stats.empty_terminators + tree.stats.solid_terminators, tree.stats.node_count + 1);
}

TEST(BspCompileNode, RandomPolygonSoupBuildsAndValidates)
{
  std::mt19937                          rng(12345);
  std::uniform_real_distribution<float> coord(0.0f, 10.0f);
  auto                                  point = [&]() { return glm::vec3(coord(rng), coord(rng), coord(rng)); };

  std::vector<qt::Convex_polygon> soup;
  while (soup.size() < 40)
  {
    qt::Convex_polygon triangle;
    triangle.vertices = {point(), point(), point()};
    // A random triangle can be nearly degenerate; keep only ones with a safe area and a sane shape.
    const glm::vec3 cross = glm::cross(triangle.vertices[1] - triangle.vertices[0], triangle.vertices[2] - triangle.vertices[0]);
    if (glm::length(cross) > 2.0f)
      soup.push_back(triangle);
  }
  const float input_area = total_area_(soup);

  for (float weight : {0.0f, 0.5f, 2.0f})
  {
    Bsp_options options;
    options.balance_weight = weight;
    const Bsp_tree tree    = compile_bsp_node(soup, options);

    std::string error;
    EXPECT_TRUE(validate_bsp(tree, error)) << "weight " << weight << ": " << error;
    EXPECT_NEAR(total_area_(tree.polygons), input_area, input_area * 1e-3f);
    EXPECT_EQ(tree.stats.polygons_out, soup.size() + tree.stats.split_count);
  }
}

TEST(BspCompileNode, CompiledPolygonsStayConvexCcw)
{
  for (float weight : {0.0f, 0.25f, 0.5f, 1.0f, 4.0f})
  {
    Bsp_options options;
    options.balance_weight = weight;
    const Bsp_tree tree    = compile_bsp_node(qt::build_test_world(), options);
    ASSERT_FALSE(tree.polygons.empty()) << "weight " << weight;

  size_t nonconvex = 0;
  size_t dups      = 0;
  size_t fan_flip  = 0;
  size_t ndc_flip  = 0;

  for (size_t pi = 0; pi < tree.polygons.size(); ++pi)
  {
    const qt::Convex_polygon& polygon = tree.polygons[pi];
    const size_t          n       = polygon.vertices.size();
    ASSERT_GE(n, 3u) << "polygon " << pi;
    const glm::vec3 normal = polygon.normal();

    for (size_t i = 0; i < n; ++i)
    {
      if (glm::length(polygon.vertices[i] - polygon.vertices[(i + 1) % n]) < 1e-6f)
        ++dups;
    }

    for (size_t i = 0; i < n; ++i)
    {
      const glm::vec3& a = polygon.vertices[i];
      const glm::vec3& b = polygon.vertices[(i + 1) % n];
      const glm::vec3& c = polygon.vertices[(i + 2) % n];
      if (glm::dot(normal, glm::cross(b - a, c - b)) < -1e-8f)
      {
        ++nonconvex;
        break;
      }
    }

    const auto idx = qt::triangulate_fan(n);
    glm::vec3  centroid(0.0f);
    for (const glm::vec3& v : polygon.vertices)
      centroid += v;
    centroid /= static_cast<float>(n);

    glm::vec3 up(0.0f, 0.0f, 1.0f);
    if (std::abs(glm::dot(up, normal)) > 0.9f)
      up = glm::vec3(0.0f, 1.0f, 0.0f);

    const glm::vec3 eye = centroid + normal;
    const glm::mat4 vp =
        glm::perspectiveRH_ZO(glm::radians(60.0f), 1.0f, 0.05f, 50.0f) * glm::lookAtRH(eye, centroid, up);

    for (size_t t = 0; t + 2 < idx.size(); t += 3)
    {
      const glm::vec3& a = polygon.vertices[idx[t]];
      const glm::vec3& b = polygon.vertices[idx[t + 1]];
      const glm::vec3& c = polygon.vertices[idx[t + 2]];
      if (glm::dot(glm::cross(b - a, c - a), normal) <= 0.0f)
        ++fan_flip;

      auto ndc_xy = [&](const glm::vec3& p)
      {
        const glm::vec4 h = vp * glm::vec4(p, 1.0f);
        return glm::vec2(h.x / h.w, h.y / h.w);
      };

      const glm::vec2 na       = ndc_xy(a);
      const glm::vec2 nb       = ndc_xy(b);
      const glm::vec2 nc       = ndc_xy(c);
      const float     area_ndc = (nb.x - na.x) * (nc.y - na.y) - (nb.y - na.y) * (nc.x - na.x);
      if (area_ndc < 0.0f)
        ++ndc_flip;
    }
  }

    EXPECT_EQ(dups, 0u) << "weight " << weight << ": split pieces have duplicate consecutive vertices";
    EXPECT_EQ(nonconvex, 0u) << "weight " << weight << ": split pieces are not convex";
    EXPECT_EQ(fan_flip, 0u) << "weight " << weight << ": fan triangles disagree with Newell";
    EXPECT_EQ(ndc_flip, 0u) << "weight " << weight << ": front-on view is CW in NDC";
  }
}

TEST(BspCompileNode, CompiledNormalsStillPointIntoEmptySpace)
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

  const Box room_a{{0.0f, 0.0f, 0.0f}, {6.0f, 6.0f, 3.0f}};
  const Box room_b{{6.0f + qt::c_wall_thickness_m, 0.0f, 0.0f}, {12.0f + qt::c_wall_thickness_m, 6.0f, 3.0f}};
  const Box door{{6.0f, 2.5f, 0.0f}, {6.0f + qt::c_wall_thickness_m, 3.5f, 2.2f}};

  for (float weight : {0.0f, 0.5f, 1.0f})
  {
    Bsp_options options;
    options.balance_weight = weight;
    const Bsp_tree tree    = compile_bsp_node(qt::build_test_world(), options);
    ASSERT_FALSE(tree.polygons.empty()) << "weight " << weight;

    for (size_t pi = 0; pi < tree.polygons.size(); ++pi)
    {
      const qt::Convex_polygon& polygon = tree.polygons[pi];
      ASSERT_GE(polygon.vertices.size(), 3u) << "polygon " << pi;
      const glm::vec3 n     = polygon.normal();
      const glm::vec3 e1    = polygon.vertices[1] - polygon.vertices[0];
      const glm::vec3 e2    = polygon.vertices[2] - polygon.vertices[0];
      const glm::vec3 cross = glm::cross(e1, e2);
      if (glm::dot(cross, cross) >= 1e-12f)
        EXPECT_GT(glm::dot(glm::normalize(cross), n), 0.999f)
            << "weight " << weight << " polygon " << pi << ": first-three cross disagrees with Newell";

      glm::vec3 centroid(0.0f);
      for (const glm::vec3& v : polygon.vertices)
        centroid += v;
      centroid /= static_cast<float>(polygon.vertices.size());
      const glm::vec3 probe    = centroid + 0.05f * n;
      const bool      in_empty = room_a.contains(probe) || room_b.contains(probe) || door.contains(probe);
      EXPECT_TRUE(in_empty) << "weight " << weight << " polygon " << pi << ": Newell points out of empty at (" << probe.x
                            << ", " << probe.y << ", " << probe.z << ")";
    }
  }
}

TEST(BspCompileNode, FrontFacesStayCcwFromRoomCameras)
{
  const Bsp_tree tree = compile_bsp_node(qt::build_test_world());
  ASSERT_FALSE(tree.polygons.empty());

  struct View
  {
    const char* name;
    glm::vec3   eye;
    glm::vec3   target;
  };

  const View views[] = {
      {"door", {2.0f, 3.0f, 1.64f}, {9.0f, 3.0f, 1.5f}},
      {"solid_wall", {2.0f, 1.5f, 1.64f}, {6.0f, 1.5f, 1.5f}},
      {"room_b", {9.0f, 3.0f, 1.64f}, {10.2f, 4.0f, 1.5f}},
      {"aux", {6.0f, -4.0f, 8.0f}, {6.0f, 3.0f, 1.5f}},
  };

  for (const View& view : views)
  {
    const glm::mat4 vp = glm::perspectiveRH_ZO(glm::radians(60.0f), 16.0f / 9.0f, 0.05f, 500.0f) *
                         glm::lookAtRH(view.eye, view.target, glm::vec3(0.0f, 0.0f, 1.0f));
    size_t newell_front_cw = 0;
    size_t newell_back_ccw = 0;
    size_t checked         = 0;

    for (const qt::Convex_polygon& polygon : tree.polygons)
    {
      const glm::vec3 n   = polygon.normal();
      const auto      idx = qt::triangulate_fan(polygon.vertices.size());
      for (size_t t = 0; t + 2 < idx.size(); t += 3)
      {
        const glm::vec3& a        = polygon.vertices[idx[t]];
        const glm::vec3& b        = polygon.vertices[idx[t + 1]];
        const glm::vec3& c        = polygon.vertices[idx[t + 2]];
        const glm::vec3  centroid = (a + b + c) / 3.0f;
        const bool       front    = glm::dot(n, view.eye - centroid) > 0.0f;
        auto             ndc_xy   = [&](const glm::vec3& p)
        {
          const glm::vec4 h = vp * glm::vec4(p, 1.0f);
          return glm::vec2(h.x / h.w, h.y / h.w);
        };

        const glm::vec4 ha = vp * glm::vec4(a, 1.0f);
        const glm::vec4 hb = vp * glm::vec4(b, 1.0f);
        const glm::vec4 hc = vp * glm::vec4(c, 1.0f);
        if (ha.w <= 0.0f || hb.w <= 0.0f || hc.w <= 0.0f)
          continue;

        const glm::vec2 na       = ndc_xy(a);
        const glm::vec2 nb       = ndc_xy(b);
        const glm::vec2 nc       = ndc_xy(c);
        const float     area_ndc = (nb.x - na.x) * (nc.y - na.y) - (nb.y - na.y) * (nc.x - na.x);
        if (std::abs(area_ndc) < 1e-8f)
          continue;

        ++checked;
        const bool ccw = area_ndc > 0.0f;
        if (front && !ccw)
          ++newell_front_cw;

        if (!front && ccw)
          ++newell_back_ccw;
      }
    }

    EXPECT_GT(checked, 0u) << view.name;
    EXPECT_EQ(newell_front_cw, 0u) << view.name << ": Newell front is CW in NDC";
    EXPECT_EQ(newell_back_ccw, 0u) << view.name << ": Newell back is CCW in NDC";
  }
}
