#pragma once

// Initial portals for the solid leaf tree (lesson 07). Pure CPU: no WebGPU, so the tests run natively.
//
// Every leaf-tree node's plane is a candidate opening. This module builds one oversized portal polygon on that
// plane, large enough to cover the whole world. Lesson 08 trims those quads against the tree until only the real
// openings between empty leaves remain.

#include <bsp/leaf_tree.h> // lesson 05
#include <geom/aabb.h> // lesson 03
#include <geom/plane.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// One portal polygon. Lesson 07 fills `polygon`, `plane`, and `node`. Later lessons add the two leaves it joins
// (08), then one-way neighbor and visibility bits (09).
struct Portal
{
  qt::Convex_polygon polygon;
  qt::Plane          plane;
  int32_t        node{-1}; // leaf-tree node whose plane this started on; -1 until assigned
};

// A square on `plane` built from the world AABB padded 25% on each axis. The square is centered on the padded box
// center projected onto the plane, with half-size half the padded diagonal, so it covers the padded world (lesson 08
// clips it down). Winding is counterclockwise seen from the front of the plane. The helper axis used to build the
// square is never parallel to the normal.
qt::Convex_polygon portal_large_quad(const qt::Plane& plane, const qt::Aabb& box);

// One oversized portal per leaf-tree node, on that node's plane. `box` is the world AABB the
// quads must cover. The result is held as a list that lesson 08 can filter and rewrite in place.
std::vector<Portal> build_initial_portals(const qt::Bsp_leaf_tree& tree, const qt::Aabb& box);

// Nearest portal the ray hits from either side (portals are double-sided debug quads). Returns -1 when nothing is hit.
// `distance_m`, when non-null, receives the hit distance from the ray origin.
int32_t pick_portal(const std::vector<Portal>& portals, const glm::vec3& origin, const glm::vec3& direction,
                    float* distance_m = nullptr);
