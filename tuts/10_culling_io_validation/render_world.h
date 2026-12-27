#pragma once

// Per-leaf draw data for the solid leaf tree (lesson 05), plus PVS-driven leaf selection (lesson 06). Pure CPU: no
// WebGPU, so the tests run natively.
//
// The mesh for a tree is build_mesh(polygons), where `polygons` is tree.polygons. Polygons are grouped per leaf, in
// that order, and build_mesh keeps each polygon's vertices and triangles together. So each leaf's triangles are one
// contiguous run of the index list, and a leaf draws with one call (Renderer::draw with fill_ranges).

#include <bsp/leaf_tree.h> // lesson 05
#include "cull_frustum.h"
#include <geom/mesh.h>     // lesson 02
#include <portal/portal.h> // lesson 06
#include <pvs/set.h>       // lesson 06

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

struct Leaf_cull_stats
{
  size_t pvs_count{0};     // leaves in the camera leaf's PVS
  size_t frustum_count{0}; // of those, whose AABB meets the frustum
  size_t portal_count{0};  // of those, kept by portal-frustum cull (equals frustum_count when the filter is off)
};

// One triangle index range per leaf, in leaf order. Every polygon must have at least 3 vertices.
std::vector<qt::Index_range> leaf_index_ranges(const qt::Bsp_leaf_tree& tree);

// tree.polygons, optionally recolored so each leaf has one flat color (the "color by leaf" view). The tree itself
// is not changed. With color_by_leaf false this is a plain copy.
qt::Convex_polys leaf_polygons(const qt::Bsp_leaf_tree& tree, bool color_by_leaf);

// A color per leaf number. Neighbouring numbers get far-apart hues (golden-ratio steps), so neighbours differ.
glm::vec3 leaf_debug_color(uint32_t leaf_index);

// The ranges for the leaves that `camera_leaf` can see according to `pvs`, in ascending leaf order. `all_ranges` is
// the full per-leaf list from leaf_index_ranges (one entry per leaf). Empty when `camera_leaf` is negative (the
// camera is in solid space: draw nothing) or out of range.
std::vector<qt::Index_range> leaf_ranges_visible(const std::vector<qt::Index_range>& all_ranges, const qt::Pvs_set& pvs,
                                                 int32_t camera_leaf);

// Like leaf_ranges_visible, then drop leaves whose AABB is fully outside `frustum`. `stats` is optional.
std::vector<qt::Index_range> leaf_ranges_visible_frustum(const std::vector<qt::Index_range>& all_ranges, const qt::Pvs_set& pvs,
                                                         int32_t camera_leaf, const qt::Bsp_leaf_tree& tree,
                                                         const std::array<qt::Plane, c_frustum_plane_count>& frustum,
                                                         Leaf_cull_stats*                                    stats = nullptr);

// Keep a PVS+AABB leaf only when it is `keep_leaf` or `keep_pvs_leaf`, or at least one of its portals
// meets the view cone (`polygon_in_frustum`: sides and far, not near). The camera leaf stays even when
// every doorway is off-screen. Not a portal-chain frustum clip: a portal can still meet the view behind a wall.
std::vector<qt::Index_range> leaf_ranges_keep_portal_frustum(const std::vector<qt::Index_range>& in_ranges,
                                                             const std::vector<qt::Index_range>& all_ranges,
                                                             const qt::Portal_set& portal_set, int32_t keep_leaf,
                                                             int32_t                                             keep_pvs_leaf,
                                                             const std::array<qt::Plane, c_frustum_plane_count>& frustum);

// Polygons of leaves whose ranges are not in `visible`, all recolored to `color`. Null `visible` treats every leaf
// as hidden. The tree itself is not changed.
qt::Convex_polys hidden_leaf_polygons(const qt::Bsp_leaf_tree& tree, const std::vector<qt::Index_range>& all_ranges,
                                      const std::vector<qt::Index_range>* visible, const glm::vec3& color);
