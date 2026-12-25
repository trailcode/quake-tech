#pragma once

// Types for the solid leaf tree (lesson 05). The compiler that fills them is lesson 06 (bsp_compile_leaf).
//
//   - A node stores only its plane, never a polygon. Its polygons live in the leaves.
//   - A child link is a node, a leaf, or solid. The link carries its kind, so traversal checks the kind before it
//     moves (a leaf index is not a node index).
//   - Leaves hang off a node's front only. A node's back is a node or solid. The types allow more, so the compiler
//     (lesson 06) and the validator enforce this rule.

#include <geom/plane.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

// No PVS row yet (before lesson 07-10 compute visibility). Leaves are numbered from 0 once the PVS exists.

namespace qt
{

constexpr uint32_t c_no_pvs_row = UINT32_MAX;

enum class Bsp_child_kind : uint8_t
{
  node,  // index into Bsp_leaf_tree::nodes
  leaf,  // index into Bsp_leaf_tree::leaves
  solid, // no index: the space behind a wall with nothing further to split it
};

// A child link. `index` is meaningful for node and leaf only.
struct Bsp_child
{
  Bsp_child_kind kind{Bsp_child_kind::solid};
  uint32_t       index{0};
};

constexpr Bsp_child bsp_child_node(uint32_t node_index)
{
  return {Bsp_child_kind::node, node_index};
}

constexpr Bsp_child bsp_child_leaf(uint32_t leaf_index)
{
  return {Bsp_child_kind::leaf, leaf_index};
}

constexpr Bsp_child bsp_child_solid()
{
  return {Bsp_child_kind::solid, 0};
}

// Plane only: the splitter. Both children are links, so the back of a node can be a node or solid, and the front a
// node or a leaf.
struct Bsp_leaf_node
{
  uint32_t  plane{0}; // index into Bsp_leaf_tree::planes
  Bsp_child front{bsp_child_solid()};
  Bsp_child back{bsp_child_solid()};
};

// A convex batch of polygons (the unit of visibility). Polygons are a range in Bsp_leaf_tree::polygons.
struct Bsp_leaf
{
  uint32_t  first_polygon{0};
  uint32_t  polygon_count{0};
  glm::vec3 bounds_min{0.0f}; // axis-aligned bounds of the leaf's polygons (see bsp_leaf_set_bounds)
  glm::vec3 bounds_max{0.0f};
  uint32_t  pvs_row{c_no_pvs_row}; // this leaf's row in the compiled PVS, once one exists
};

// Counters the leaf compiler fills in (lesson 06). validate_bsp_leaf checks them against the arrays.
struct Bsp_leaf_stats
{
  size_t   node_count{0};
  size_t   leaf_count{0};
  size_t   polygons_in{0};       // polygons handed to the compiler
  size_t   polygons_out{0};      // polygons stored in leaves (grows when polygons are split)
  size_t   split_count{0};       // how many times a polygon was cut
  size_t   solid_terminators{0}; // node backs that are solid
  uint32_t max_depth{0};         // nodes on the longest root-to-terminator path (root is 1)
};

struct Bsp_leaf_tree
{
  std::vector<Bsp_leaf_node>  nodes;
  std::vector<Plane>          planes;
  std::vector<Bsp_leaf>       leaves;
  std::vector<Convex_polygon> polygons; // grouped per leaf
  Bsp_child                   root{bsp_child_solid()};
  Bsp_leaf_stats              stats;
};

// Sets leaf.bounds_min / bounds_max from the leaf's polygon range in `polygons`. A leaf with no polygons gets zero
// bounds.
void bsp_leaf_set_bounds(Bsp_leaf& leaf, const std::vector<Convex_polygon>& polygons);

} // namespace qt
