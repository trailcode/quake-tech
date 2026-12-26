#pragma once

// Runtime BSP queries on the solid leaf tree: camera leaf, collision, leaf line of sight.
// Production compile path (portals, PVS, draw) needs only this header, not compile_node.h.

#include <bsp/leaf_tree.h>
#include <geom/aabb.h> // lesson 03

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// The leaf that contains `point`, or -1 when the point is in solid space. A point on a node plane counts as front.
// Iterative (no recursion): a deep tree cannot overflow the stack.

namespace qt
{

int32_t bsp_find_leaf(const Bsp_leaf_tree& tree, const glm::vec3& point);

// True if `point` is in solid space (same answer as the solid node oracle for every point; tests check this).
bool classify_point_solid(const Bsp_leaf_tree& tree, const glm::vec3& point);

// True if nothing blocks a -> b. Blocked in solid space or when crossing a leaf face inside that face (a wall).
bool line_of_sight_clear(const Bsp_leaf_tree& tree, const glm::vec3& a, const glm::vec3& b);

// True if the axis-aligned box overlaps solid space or a wall face by more than 1 mm; touching is free.
bool bsp_aabb_overlaps_solid(const Bsp_leaf_tree& tree, const Aabb& box);

// Painter's order for leaf indices (into tree.leaves), farthest first. Solid children emit nothing.
void bsp_leaves_back_to_front(const Bsp_leaf_tree& tree, const glm::vec3& eye, std::vector<uint32_t>& order);

} // namespace qt
