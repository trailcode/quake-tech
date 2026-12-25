#pragma once

// Solid node BSP compiler: polygons in, flat-array tree out.
//
// Solid-node convention (lesson 04): every node holds a splitter plane plus the polygons lying on it
// (same facing as the plane). The FRONT of a node is empty space unless a child node says otherwise, and
// the BACK of a node is solid space unless a child node says otherwise. So a child index is either a node
// index (>= 0) or one of two sentinels: c_child_solid or c_child_empty.
//
// Flat arrays, indices instead of pointers: the tree serializes trivially (lesson 11) and a traversal
// touches contiguous memory. Nodes are stored in pre-order (a node always comes before its children).
//
// Polygon facing matters. A polygon on the splitter plane that faces the same way as the plane stays in the
// node; one that faces the opposite way is sent to the back list (two coplanar polygons with opposite normals
// are how the test world builds its shared wall).

#include <geom/polygon.h> // lesson 02
#include <geom/plane.h>   // lesson 03

#include <cstdint>
#include <string>
#include <vector>

namespace qt
{

constexpr int32_t c_child_solid = -1; // the region behind a polygon with nothing further to split it
constexpr int32_t c_child_empty = -2; // the region in front of a polygon with nothing further to split it

struct Bsp_node
{
  int32_t  plane{0};                  // index into Bsp_tree::planes
  int32_t  front{c_child_empty};      // node index or sentinel
  int32_t  back{c_child_solid};       // node index or sentinel
  uint32_t first_polygon{0};          // range in Bsp_tree::polygons: the polygons lying on this node's plane
  uint32_t polygon_count{0};
  uint32_t depth{1};                  // root is 1
};

struct Bsp_stats
{
  size_t   node_count{0};
  uint32_t max_depth{0};              // nodes on the longest root-to-terminator path
  size_t   polygons_in{0};            // polygons handed to the compiler
  size_t   polygons_out{0};           // polygons stored in the tree (grows when polygons are split)
  size_t   split_count{0};            // how many times a polygon was cut
  size_t   empty_terminators{0};      // child links that are c_child_empty
  size_t   solid_terminators{0};      // child links that are c_child_solid
};

struct Bsp_tree
{
  std::vector<Bsp_node>       nodes;
  std::vector<Plane>          planes;
  std::vector<Convex_polygon> polygons; // after splitting; grouped per node
  int32_t                     root{c_child_empty}; // no geometry at all: everything is empty
  Bsp_stats                   stats;
};

struct Bsp_options
{
  // Score = splits + balance_weight * |front - back|. 0 chases the fewest cuts (deep, lopsided trees);
  // a large value chases balance (shallow trees, more cuts). Lower score wins.
  float balance_weight{0.5f};
};

// The splitter score for one candidate: `splits` polygons cut, `front` and `back` polygon counts it produces
// (a cut polygon counts on both sides). Exposed so tests and the UI can reproduce the choice.
float score_splitter(size_t splits, size_t front, size_t back, float balance_weight);

// Compile a polygon list. Every polygon must be convex, planar, and have a non-zero area. The input is
// not modified. Recursion depth equals tree depth; a debug assert catches runaway splitting (WASM stacks are small).
Bsp_tree compile_bsp_node(const std::vector<Convex_polygon>& polygons, const Bsp_options& options = {});

// Structural checks used by the tests and available in debug builds: indices in range, every node reachable
// exactly once, polygon ranges cover the polygon array once, every node polygon lies on its plane and faces
// the same way, stats agree with the arrays. Returns false and fills `error` on the first failure.
bool validate_bsp(const Bsp_tree& tree, std::string& error);

} // namespace qt
