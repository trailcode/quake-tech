// Tests for the tree viewer helpers in bsp_query.h: camera path, polygon owners, subtree flags, nodes in view.

#include <bsp/query.h> // lesson 04
#include <render/camera.h> // lesson 02
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace
{
const std::vector<float> c_weights = {0.0f, 0.5f, 2.0f};

qt::Bsp_tree compile_world_(float weight)
{
  qt::Bsp_options options;
  options.balance_weight = weight;
  return qt::compile_bsp_node(qt::build_test_world(), options);
}

// The node whose plane has this normal and distance (normal . p = distance), or -1.
int32_t find_node_by_plane_(const qt::Bsp_tree& tree, const glm::vec3& normal, float distance)
{
  for (size_t n = 0; n < tree.nodes.size(); ++n)
    if (const qt::Plane& plane = tree.planes[static_cast<size_t>(tree.nodes[n].plane)];
        glm::dot(plane.normal, normal) > 0.999f && std::fabs(plane.distance - distance) < 1e-3f)
      return static_cast<int32_t>(n);

  return -1;
}

size_t count_flags_(const std::vector<uint8_t>& flags)
{
  return static_cast<size_t>(std::count(flags.begin(), flags.end(), uint8_t{1}));
}
} // namespace

TEST(BspQueryView, FindPathAgreesWithClassifyPointSolid)
{
  std::mt19937                          rng(77);
  std::uniform_real_distribution<float> x(-1.0f, 13.0f), y(-1.0f, 7.0f), z(-1.0f, 4.0f);
  for (float weight : c_weights)
  {
    const qt::Bsp_tree             tree = compile_world_(weight);
    std::vector<qt::Bsp_path_step> path;
    for (int i = 0; i < 500; ++i)
    {
      const glm::vec3 p(x(rng), y(rng), z(rng));
      const int32_t   end = qt::bsp_find_path(tree, p, path);
      EXPECT_EQ(end == qt::c_child_solid, qt::classify_point_solid(tree, p)) << "weight " << weight;
      ASSERT_FALSE(path.empty());
      EXPECT_EQ(path.front().node, tree.root);
      for (size_t s = 0; s < path.size(); ++s)
      {
        const qt::Bsp_node& node = tree.nodes[static_cast<size_t>(path[s].node)];
        const int32_t   next = path[s].went_back ? node.back : node.front;
        EXPECT_EQ(next, s + 1 < path.size() ? path[s + 1].node : end);
      }
    }
  }
}

TEST(BspQueryView, FindPathOnAnEmptyTreeIsEmptyAndLandsInEmpty)
{
  const qt::Bsp_tree             tree = qt::compile_bsp_node({});
  std::vector<qt::Bsp_path_step> path = {{3, true}};
  EXPECT_EQ(qt::bsp_find_path(tree, glm::vec3(0.0f), path), qt::c_child_empty);
  EXPECT_TRUE(path.empty());
}

TEST(BspQueryView, PolygonOwnersMatchEachNodesPolygonRange)
{
  const qt::Bsp_tree             tree   = compile_world_(0.5f);
  const std::vector<int32_t> owners = qt::bsp_polygon_owners(tree);
  ASSERT_EQ(owners.size(), tree.polygons.size());
  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    for (uint32_t k = 0; k < tree.nodes[n].polygon_count; ++k)
      EXPECT_EQ(owners[tree.nodes[n].first_polygon + k], static_cast<int32_t>(n));
  }
  for (int32_t owner : owners)
    EXPECT_GE(owner, 0); // every polygon belongs to some node
}

TEST(BspQueryView, SubtreeFlagsCoverTheNodeAndItsDescendantsOnly)
{
  const qt::Bsp_tree tree = compile_world_(0.5f);

  EXPECT_EQ(count_flags_(qt::bsp_subtree_nodes(tree, tree.root)), tree.nodes.size());
  EXPECT_EQ(count_flags_(qt::bsp_subtree_nodes(tree, -1)), 0u);

  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    const std::vector<uint8_t> sub  = qt::bsp_subtree_nodes(tree, static_cast<int32_t>(n));
    const qt::Bsp_node&            node = tree.nodes[n];
    EXPECT_EQ(sub[n], 1);

    // Size = this node + the front subtree + the back subtree (the two never overlap in a tree).
    size_t expected = 1;
    if (node.front >= 0)
      expected += count_flags_(qt::bsp_subtree_nodes(tree, node.front));

    if (node.back >= 0)
      expected += count_flags_(qt::bsp_subtree_nodes(tree, node.back));
    EXPECT_EQ(count_flags_(sub), expected) << "node " << n;

    // Nothing above a node is inside it.
    if (static_cast<int32_t>(n) != tree.root)
      EXPECT_EQ(sub[static_cast<size_t>(tree.root)], 0) << "node " << n;
  }
}

TEST(BspQueryView, NodesInViewKeepFacingNodesAheadAndDropBehindOrBackFacing)
{
  const qt::Bsp_tree tree = compile_world_(0.5f);
  qt::Camera     camera; // starts in room A at (2, 3, 1.6) looking along +X
  const float    aspect = 16.0f / 10.0f;

  std::vector<uint8_t> in_view;
  qt::bsp_nodes_in_view(tree, camera.projection(aspect) * camera.view(), camera.position, in_view);
  ASSERT_EQ(in_view.size(), tree.nodes.size());

  const int32_t room_a_facing_wall = find_node_by_plane_(tree, glm::vec3(-1, 0, 0), -6.0f); // x = 6, faces room A
  const int32_t room_b_facing_wall =
      find_node_by_plane_(tree, glm::vec3(1, 0, 0), 6.0f + qt::c_wall_thickness_m);            // x = 6.25, faces room B
  const int32_t west_wall          = find_node_by_plane_(tree, glm::vec3(1, 0, 0), 0.0f);   // x = 0, behind the camera
  ASSERT_GE(room_a_facing_wall, 0);
  ASSERT_GE(room_b_facing_wall, 0);
  ASSERT_GE(west_wall, 0);

  EXPECT_EQ(in_view[static_cast<size_t>(room_a_facing_wall)], 1); // ahead and facing the eye
  EXPECT_EQ(in_view[static_cast<size_t>(room_b_facing_wall)], 0); // its polygons face away
  EXPECT_EQ(in_view[static_cast<size_t>(west_wall)], 0);          // faces the eye but is behind it

  // Turn around: the west wall is now ahead and the shared wall drops out of view.
  camera.yaw_rad = glm::pi<float>();
  qt::bsp_nodes_in_view(tree, camera.projection(aspect) * camera.view(), camera.position, in_view);
  EXPECT_EQ(in_view[static_cast<size_t>(west_wall)], 1);
  EXPECT_EQ(in_view[static_cast<size_t>(room_a_facing_wall)], 0);
}
