#pragma once

// BSP tree clipper for brush CSG (lesson 13). Push polygons through another brush's solid-node tree;
// keep or discard by solid vs empty; coplanar policy from csg_bool. Deleted flags retire split inputs.

#include <csg/bool.h> // lesson 12
#include "csg_brush.h"
#include "csg_fixture.h"
#include <geom/polygon.h> // lesson 02

#include <cstdint>
#include <vector>

// Flip winding (and thus Newell facing) for difference cavity walls.
std::vector<qt::Convex_polygon> csg_invert_polys(const std::vector<qt::Convex_polygon>& polys);

// Clip one polygon through `tree` starting at `node`. Appends kept pieces to `out`.
// `keep_inside` true keeps solid-leaf fragments; false keeps empty-leaf fragments.
// Coplanar On pieces use `op` / `from_a` policy against the node plane.
void csg_clip_poly_to_tree(const qt::Convex_polygon& poly, const qt::Bsp_tree& tree, int32_t node, bool keep_inside, qt::Csg_op op,
                           bool from_a, std::vector<qt::Convex_polygon>& out);

// For each non-deleted polygon: mark it deleted, clip against the tree, append survivors with deleted=0.
void csg_clip_polys_to_tree(std::vector<qt::Convex_polygon>& polys, std::vector<uint8_t>& deleted, const qt::Bsp_tree& tree,
                            bool keep_inside, qt::Csg_op op, bool from_a);

// Boolean of two brushes. Result fragments carry source A/B and flipped for difference cavity walls.
std::vector<Csg_fragment> csg_clip(qt::Csg_op op, const Csg_brush& a, const Csg_brush& b);
