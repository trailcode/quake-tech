#include "render_world.h"

#include <cassert>
#include <cstddef>
#include <cmath>

std::vector<qt::Index_range> leaf_index_ranges(const qt::Bsp_leaf_tree& tree)
{
  // first_index[i] is the first triangle index of polygon i; the last entry is the total.
  std::vector<uint32_t> first_index(tree.polygons.size() + 1, 0);
  for (size_t i = 0; i < tree.polygons.size(); ++i)
  {
    const size_t vertex_count = tree.polygons[i].vertices.size();
    assert(vertex_count >= 3 && "a polygon needs at least three vertices");
    // A convex polygon with n vertices is a fan of n - 2 triangles, three indices each (see build_mesh).
    first_index[i + 1] = first_index[i] + static_cast<uint32_t>(3 * (vertex_count - 2));
  }

  std::vector<qt::Index_range> ranges;
  ranges.reserve(tree.leaves.size());
  for (const qt::Bsp_leaf& leaf : tree.leaves)
  {
    const uint32_t first = first_index[leaf.first_polygon];
    const uint32_t end   = first_index[leaf.first_polygon + leaf.polygon_count];
    ranges.push_back({first, end - first});
  }
  return ranges;
}

qt::Convex_polys leaf_polygons(const qt::Bsp_leaf_tree& tree, bool color_by_leaf)
{
  qt::Convex_polys polygons = tree.polygons;
  if (!color_by_leaf)
    return polygons;

  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    const qt::Bsp_leaf& info  = tree.leaves[leaf];
    const glm::vec3     color = leaf_debug_color(static_cast<uint32_t>(leaf));
    for (uint32_t k = 0; k < info.polygon_count; ++k)
      polygons[info.first_polygon + k].color = color;
  }
  return polygons;
}

glm::vec3 leaf_debug_color(uint32_t leaf_index)
{
  // Golden-ratio hue steps, then HSV to RGB at fixed saturation and value.
  const float hue    = std::fmod(static_cast<float>(leaf_index) * 0.618034f, 1.0f);
  const float h6     = hue * 6.0f;
  const int   sector = static_cast<int>(h6);
  const float f      = h6 - static_cast<float>(sector);
  const float v      = 0.95f;
  const float s      = 0.55f;
  const float p      = v * (1.0f - s);
  const float q      = v * (1.0f - s * f);
  const float t      = v * (1.0f - s * (1.0f - f));
  switch (sector % 6)
  {
  case 0:
    return {v, t, p};
  case 1:
    return {q, v, p};
  case 2:
    return {p, v, t};
  case 3:
    return {p, q, v};
  case 4:
    return {t, p, v};
  default:
    return {v, p, q};
  }
}

std::vector<qt::Index_range> leaf_ranges_visible(const std::vector<qt::Index_range>& all_ranges, const qt::Pvs_set& pvs,
                                                 int32_t camera_leaf)
{
  std::vector<qt::Index_range> out;
  if (camera_leaf < 0 || static_cast<size_t>(camera_leaf) >= pvs.leaf_count)
    return out;

  std::vector<uint32_t> visible;
  qt::pvs_visible_leaves(pvs, static_cast<uint32_t>(camera_leaf), visible);
  out.reserve(visible.size());
  for (uint32_t leaf : visible)
  {
    if (leaf < all_ranges.size())
      out.push_back(all_ranges[leaf]);
  }
  return out;
}

std::vector<qt::Index_range> leaf_ranges_visible_frustum(const std::vector<qt::Index_range>& all_ranges, const qt::Pvs_set& pvs,
                                                         int32_t camera_leaf, const qt::Bsp_leaf_tree& tree,
                                                         const std::array<qt::Plane, c_frustum_plane_count>& frustum,
                                                         Leaf_cull_stats*                                    stats)
{
  Leaf_cull_stats  local;
  Leaf_cull_stats& out_stats = stats ? *stats : local;
  out_stats                  = {};

  std::vector<qt::Index_range> out;
  if (camera_leaf < 0 || static_cast<size_t>(camera_leaf) >= pvs.leaf_count)
    return out;

  std::vector<uint32_t> visible;
  qt::pvs_visible_leaves(pvs, static_cast<uint32_t>(camera_leaf), visible);
  out_stats.pvs_count = visible.size();
  out.reserve(visible.size());
  for (uint32_t leaf : visible)
  {
    if (!(leaf < all_ranges.size() && leaf < tree.leaves.size()))
      continue;

    const qt::Bsp_leaf& info = tree.leaves[leaf];
    if (!aabb_in_frustum(info.bounds, frustum))
      continue;

    out.push_back(all_ranges[leaf]);
    ++out_stats.frustum_count;
  }
  out_stats.portal_count = out_stats.frustum_count;
  return out;
}

namespace
{
int32_t leaf_of_range_(const std::vector<qt::Index_range>& all_ranges, const qt::Index_range& range)
{
  for (size_t i = 0; i < all_ranges.size(); ++i)
  {
    if (all_ranges[i].first == range.first && all_ranges[i].count == range.count)
      return static_cast<int32_t>(i);
  }
  return -1;
}

bool leaf_portal_in_frustum_(const qt::Portal_set& portal_set, int32_t leaf,
                             const std::array<qt::Plane, c_frustum_plane_count>& frustum)
{
  if (leaf < 0 || static_cast<size_t>(leaf) >= portal_set.by_leaf.size())
    return false;

  for (uint32_t pi : portal_set.by_leaf[static_cast<size_t>(leaf)])
  {
    if (pi < portal_set.portals.size() && polygon_in_frustum(portal_set.portals[pi].polygon, frustum))
      return true;
  }
  return false;
}
} // namespace

std::vector<qt::Index_range> leaf_ranges_keep_portal_frustum(const std::vector<qt::Index_range>& in_ranges,
                                                             const std::vector<qt::Index_range>& all_ranges,
                                                             const qt::Portal_set& portal_set, int32_t keep_leaf,
                                                             int32_t                                             keep_pvs_leaf,
                                                             const std::array<qt::Plane, c_frustum_plane_count>& frustum)
{
  std::vector<qt::Index_range> out;
  out.reserve(in_ranges.size());
  for (const qt::Index_range& range : in_ranges)
  {
    const int32_t leaf = leaf_of_range_(all_ranges, range);
    if (leaf < 0)
      continue;

    if (leaf == keep_leaf || leaf == keep_pvs_leaf || leaf_portal_in_frustum_(portal_set, leaf, frustum))
      out.push_back(range);
  }
  return out;
}

qt::Convex_polys hidden_leaf_polygons(const qt::Bsp_leaf_tree& tree, const std::vector<qt::Index_range>& all_ranges,
                                      const std::vector<qt::Index_range>* visible, const glm::vec3& color)
{
  std::vector<uint8_t> drawn(tree.leaves.size(), 0);
  if (visible)
  {
    for (const qt::Index_range& range : *visible)
    {
      for (size_t leaf = 0; leaf < all_ranges.size(); ++leaf)
      {
        if (!(all_ranges[leaf].first == range.first && all_ranges[leaf].count == range.count))
          continue;

        if (leaf < drawn.size())
          drawn[leaf] = 1;
        break;
      }
    }
  }

  qt::Convex_polys polygons;
  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    if (drawn[leaf] != 0)
      continue;

    const qt::Bsp_leaf& info = tree.leaves[leaf];
    for (uint32_t k = 0; k < info.polygon_count; ++k)
    {
      const size_t pi = static_cast<size_t>(info.first_polygon) + k;
      if (!(pi < tree.polygons.size()))
        continue;

      qt::Convex_poly poly = tree.polygons[pi];
      poly.color           = color;
      polygons.push_back(std::move(poly));
    }
  }
  return polygons;
}
