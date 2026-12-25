#pragma once

// Portal records for the solid leaf tree (lessons 07-08). Generation and clipping live in portal/ops.h.

#include <geom/plane.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <cstdint>
#include <vector>

// One portal polygon. `leaf_a` / `leaf_b` are set by lesson 08 once the portal joins two empty leaves (-1 until then).

namespace qt
{

struct Portal
{
  Convex_polygon polygon;
  Plane          plane;
  int32_t        node{-1};    // leaf-tree node whose plane this started on; -1 until assigned
  int32_t        leaf_a{-1};  // empty leaf on the front of `plane` (when both leaves are known)
  int32_t        leaf_b{-1};  // empty leaf on the back of `plane`
};

// Final portals plus the per-leaf index lists (each leaf's portals, as indices into `portals`).
struct Portal_set
{
  std::vector<Portal>                 portals;
  std::vector<std::vector<uint32_t>> by_leaf; // size == leaf count
};

} // namespace qt
