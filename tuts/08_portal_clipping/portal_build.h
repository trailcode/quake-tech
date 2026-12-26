#pragma once

// Portal generation for the solid leaf tree (lessons 07-08). Pure CPU: no WebGPU, so the tests run natively.
//
// Lesson 07: one oversized portal per node plane. Lesson 08: clip those against the tree, keep fragments that sit
// between two empty leaves, drop duplicates and degenerates, and attach each survivor to its two leaves.

#include <bsp/leaf_tree.h> // lesson 05
#include <geom/aabb.h> // lesson 03
#include <geom/plane.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// One portal polygon. `leaf_a` / `leaf_b` are set by lesson 08 once the portal joins two empty leaves (-1 until then).
struct Portal
{
  qt::Convex_polygon polygon;
  qt::Plane          plane;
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

// A square on `plane` built from the world AABB padded 25% on each axis. The square is centered on the padded box
// center projected onto the plane, with half-size half the padded diagonal, so it covers the padded world. Winding is
// counterclockwise seen from the front of the plane.
qt::Convex_polygon portal_large_quad(const qt::Plane& plane, const qt::Aabb& box);

// One oversized portal per leaf-tree node, on that node's plane.
std::vector<Portal> build_initial_portals(const qt::Bsp_leaf_tree& tree, const qt::Aabb& box);

// Keep the part of `polygon` on the front (keep_front) or back (!keep_front) of `plane`. Returns false when nothing
// is left. Built on classify_polygon / split_polygon (lesson 03).
bool clip_portal_to_plane(const qt::Plane& plane, qt::Convex_polygon& polygon, bool keep_front);

// Clip every initial portal from the root, keep fragments with exactly two empty leaves, drop duplicates (same two
// leaves: keep the larger area) and degenerates (< 3 vertices), and fill per-leaf portal index lists.
Portal_set build_portals(const qt::Bsp_leaf_tree& tree, const qt::Aabb& box);

// Nearest portal the ray hits from either side. Returns -1 when nothing is hit. `distance_m`, when non-null, receives
// the hit distance from the ray origin.
int32_t pick_portal(const std::vector<Portal>& portals, const glm::vec3& origin, const glm::vec3& direction,
                    float* distance_m = nullptr);
