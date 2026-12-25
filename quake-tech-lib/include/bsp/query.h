#pragma once

// Oracle and viewer queries on the solid node tree (lesson 04): painter's order, line of sight, and ui_bsp_tree
// helpers. Runtime walk / collision / camera leaf live in <bsp/query_leaf.h>.

#include <bsp/compile_node.h> // lesson 04
#include <bsp/query_leaf.h>   // lesson 06

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

bool classify_point_solid(const Bsp_tree& tree, const glm::vec3& point);
bool line_of_sight_clear(const Bsp_tree& tree, const glm::vec3& a, const glm::vec3& b);
bool bsp_aabb_overlaps_solid(const Bsp_tree& tree, const glm::vec3& mins, const glm::vec3& maxs);
void bsp_back_to_front(const Bsp_tree& tree, const glm::vec3& eye, std::vector<uint32_t>& order);

struct Bsp_path_step
{
  int32_t node{0};
  bool    went_back{false};
};

int32_t              bsp_find_path(const Bsp_tree& tree, const glm::vec3& point, std::vector<Bsp_path_step>& path);
bool                 bsp_path_to_terminator(const Bsp_tree& tree, int32_t parent, bool is_back, std::vector<Bsp_path_step>& path);
std::vector<int32_t> bsp_polygon_owners(const Bsp_tree& tree);
std::vector<uint8_t> bsp_subtree_nodes(const Bsp_tree& tree, int32_t node);
void                 bsp_nodes_in_view(const Bsp_tree& tree, const glm::mat4& view_proj, const glm::vec3& eye,
                                       std::vector<uint8_t>& visible);
