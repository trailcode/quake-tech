#pragma once

// Queries against a compiled solid node tree (bsp_compile_node.h): point classification, line of sight,
// and back-to-front draw order. All of them walk the tree once; none allocate except the draw order list.

#include "bsp_compile_node.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// True if the point lies in solid space (behind a polygon with nothing in front of the solid side to
// say otherwise). A point exactly on a node plane counts as in front (empty side).
bool classify_point_solid(const Bsp_tree& tree, const glm::vec3& point);

// True if nothing blocks the straight segment a -> b. The segment is blocked when it
//   - passes through solid space (including when `a` or `b` is solid), or
//   - crosses a node's plane inside one of that node's polygons (a wall).
// The second rule matters because the test world's walls have no thickness: two empty rooms touch across
// a zero-thickness polygon, and solid space alone could never block a segment through it. A segment that
// merely lies in a wall's plane is not blocked.
bool line_of_sight_clear(const Bsp_tree& tree, const glm::vec3& a, const glm::vec3& b);

// True if the axis-aligned box [mins, maxs] overlaps solid space or a wall face by more than 1 mm.
// Touching a wall does not count, so the box can rest against a wall and slide along it.
bool bsp_aabb_overlaps_solid(const Bsp_tree& tree, const glm::vec3& mins, const glm::vec3& maxs);

// Painter's order for `eye`: polygon indices (into tree.polygons), farthest first. At each node the far
// subtree is emitted, then the node's own polygons, then the near subtree, so a later polygon can never be
// hidden behind an earlier one. `order` is cleared first.
void bsp_back_to_front(const Bsp_tree& tree, const glm::vec3& eye, std::vector<uint32_t>& order);

// --- Helpers for the tree viewer (ui_bsp_tree.h) ---

// One step of the walk that classifies a point: the node tested and which child the point went to.
struct Bsp_path_step
{
  int32_t node{0};
  bool    went_back{false}; // false: front child (on the plane counts as front, like classify_point_solid)
};

// The nodes a point visits from the root down, and the terminator it lands in (c_child_solid or c_child_empty).
// `path` is cleared first. The returned terminator agrees with classify_point_solid.
int32_t bsp_find_path(const Bsp_tree& tree, const glm::vec3& point, std::vector<Bsp_path_step>& path);

// Path from the root to the terminator hanging off `parent` (front when is_back is false, back when true).
// The last step is {parent, is_back}. Returns false when parent is out of range or that child is a node, not a
// terminator. `path` is cleared first.
bool bsp_path_to_terminator(const Bsp_tree& tree, int32_t parent, bool is_back, std::vector<Bsp_path_step>& path);

// For each polygon in tree.polygons, the index of the node that owns it.
std::vector<int32_t> bsp_polygon_owners(const Bsp_tree& tree);

// One flag per node: 1 for `node` and every node below it (both children, recursively), 0 elsewhere.
std::vector<uint8_t> bsp_subtree_nodes(const Bsp_tree& tree, int32_t node);

// One flag per node: 1 when the node is plausibly seen from `eye` through `view_proj`:
//   - the eye is strictly on the front side of the node's plane (its polygons face the eye), and
//   - at least one of its polygons is not entirely outside one frustum plane.
// Occlusion is ignored (a wall behind another wall still counts), which is exactly the gap a PVS closes later.
// `view_proj` is the same matrix the renderer uses (WebGPU depth 0..1). `visible` is resized to the node count.
void bsp_nodes_in_view(const Bsp_tree& tree, const glm::mat4& view_proj, const glm::vec3& eye, std::vector<uint8_t>& visible);
