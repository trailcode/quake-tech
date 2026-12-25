#pragma once

// Solid leaf BSP compiler (lesson 06): polygons in, solid leaf tree out (bsp_leaf_tree.h).
//
// It follows the node compiler (lesson 04) with one change. A splitter is chosen only among polygons that
// are not yet used, and the chosen polygon is marked used. Recursion stops at a region's front or back list:
//   - front list with no unused polygon: the front is a LEAF. Its polygons are the front list, all used.
//   - back list with no unused polygon: the back is SOLID.
// A leaf is convex because each of its polygons is a piece of a splitter the path passed through, so the leaf
// lies in front of every one of them.
//
// Facing rules are the same as lesson 04: a coplanar polygon with the same facing as the splitter goes to the
// front list, one facing the other way goes to the back list.

#include <bsp/leaf_tree.h> // lesson 05
#include <geom/polygon.h> // lesson 02

#include <cstddef>
#include <string>
#include <vector>

struct Bsp_leaf_options
{
  // Same score as lesson 04: splits + balance_weight * |front - back|, lower wins, ties to the first candidate.
  float balance_weight{0.5f};
};

// The splitter the compiler would pick next: the lowest-score polygon among the unused ones. Returns
// polygons.size() when every polygon is already used (there is nothing left to split with). Exposed so the
// tests can check that a used polygon is never picked again.
size_t choose_leaf_splitter(const std::vector<qt::Convex_polygon>& polygons, float balance_weight);

// Compile a polygon list. Every polygon must be convex, planar, and non-degenerate. The input is not modified;
// its used_as_splitter flags are ignored (the compiler owns them). An empty list gives a single empty leaf root.
qt::Bsp_leaf_tree compile_bsp_leaf(const std::vector<qt::Convex_polygon>& polygons, const Bsp_leaf_options& options = {});

// Structural checks: child indices in range, every node and leaf reachable exactly once, leaves hang only off a
// node's front, every leaf polygon is used and owned by one leaf, every leaf is convex (all leaf vertices lie in
// front of or on each leaf polygon), and the stats agree with the arrays. Returns false and fills `error` on the
// first failure.
bool validate_bsp_leaf(const qt::Bsp_leaf_tree& tree, std::string& error);
