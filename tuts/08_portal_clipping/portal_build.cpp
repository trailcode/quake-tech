#include "portal_build.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace
{
constexpr uint32_t c_max_clip_depth = 256;

// A portal fragment while it walks the tree: polygon on `plane`, plus up to two leaf owners found so far.
struct Fragment_
{
  qt::Convex_polygon polygon;
  qt::Plane          plane;
  int32_t        node{-1};
  int32_t        leaves[2]{-1, -1};
  int            leaf_count{0};
};

bool clip_polygon_keep_(const qt::Plane& plane, qt::Convex_polygon& polygon, bool keep_front);
std::vector<Fragment_> clip_fragment_(const qt::Bsp_leaf_tree& tree, qt::Bsp_child at, Fragment_ frag, uint32_t depth);
void                   add_leaf_owner_(Fragment_& frag, int32_t leaf);
bool                   same_leaf_pair_(int32_t a0, int32_t b0, int32_t a1, int32_t b1);
void                   order_leaves_by_plane_(const qt::Bsp_leaf_tree& tree, Portal& portal);
glm::vec3              leaf_center_(const qt::Bsp_leaf_tree& tree, int32_t leaf);

// Grow the world AABB by 25% on each axis so the initial portal square has a margin past the walls.
qt::Aabb padded_portal_box_(const qt::Aabb& box)
{
  return qt::aabb_from_center_half(box.center(), 0.5f * 1.25f * box.extent());
}

} // namespace

qt::Convex_polygon portal_large_quad(const qt::Plane& plane, const qt::Aabb& box)
{
  // A basis (u, v) in the plane with u x v = normal, so the square is counterclockwise seen from the front. The
  // helper is the axis farthest from the normal, so it is never parallel to it.
  const glm::vec3 n      = plane.normal;
  const glm::vec3 helper = (std::fabs(n.z) < 0.9f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 u      = glm::normalize(glm::cross(helper, n));
  const glm::vec3 v      = glm::cross(n, u);

  // Pad the world AABB 25%, then cover that padded box. Projection never moves a point farther from the projected
  // center, so a half-size of half the padded diagonal covers the padded world.
  const qt::Aabb  padded = padded_portal_box_(box);
  const glm::vec3 center = padded.center();
  const glm::vec3 foot   = center - n * plane.signed_distance(center);
  const float     half   = 0.5f * glm::length(padded.extent());

  qt::Convex_polygon square;
  square.vertices = {foot - half * u - half * v, foot + half * u - half * v, foot + half * u + half * v,
                     foot - half * u + half * v};
  return square;
}

std::vector<Portal> build_initial_portals(const qt::Bsp_leaf_tree& tree, const qt::Aabb& box)
{
  std::vector<Portal> portals;
  portals.reserve(tree.nodes.size());
  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    Portal portal;
    portal.plane   = tree.planes[tree.nodes[n].plane];
    portal.polygon = portal_large_quad(portal.plane, box);
    portal.node    = static_cast<int32_t>(n);
    portals.push_back(portal);
  }
  return portals;
}

bool clip_portal_to_plane(const qt::Plane& plane, qt::Convex_polygon& polygon, bool keep_front)
{
  return clip_polygon_keep_(plane, polygon, keep_front);
}

Portal_set build_portals(const qt::Bsp_leaf_tree& tree, const qt::Aabb& box)
{
  Portal_set out;
  out.by_leaf.resize(tree.leaves.size());

  const std::vector<Portal> initials = build_initial_portals(tree, box);
  for (const Portal& initial : initials)
  {
    Fragment_ frag;
    frag.polygon = initial.polygon;
    frag.plane   = initial.plane;
    frag.node    = initial.node;

    const std::vector<Fragment_> survivors = clip_fragment_(tree, tree.root, frag, 1);
    for (const Fragment_& piece : survivors)
    {
      if (piece.leaf_count != 2)
        continue;

      if (piece.polygon.vertices.size() < 3 || piece.polygon.area() < 1e-6f)
        continue;

      Portal candidate;
      candidate.polygon = piece.polygon;
      candidate.plane   = piece.plane;
      candidate.node    = piece.node;
      candidate.leaf_a  = piece.leaves[0];
      candidate.leaf_b  = piece.leaves[1];
      order_leaves_by_plane_(tree, candidate);

      // Same two leaves: keep the larger area. A smaller fragment that bridges the same pair is a leftover of another
      // node's oversized portal and must not replace the real opening.
      size_t replace = out.portals.size();
      bool   drop    = false;
      for (size_t i = 0; i < out.portals.size(); ++i)
      {
        if (!same_leaf_pair_(out.portals[i].leaf_a, out.portals[i].leaf_b, candidate.leaf_a, candidate.leaf_b))
          continue;

        if (candidate.polygon.area() > out.portals[i].polygon.area())
          replace = i;
        else
          drop = true;
        break;
      }
      if (drop)
        continue;

      if (replace == out.portals.size())
      {
        const uint32_t index = static_cast<uint32_t>(out.portals.size());
        out.portals.push_back(candidate);
        out.by_leaf[static_cast<size_t>(candidate.leaf_a)].push_back(index);
        out.by_leaf[static_cast<size_t>(candidate.leaf_b)].push_back(index);
      }
      else
        out.portals[replace] = candidate;
    }
  }
  return out;
}

int32_t pick_portal(const std::vector<Portal>& portals, const glm::vec3& origin, const glm::vec3& direction,
                    float* distance_m)
{
  int32_t     best    = -1;
  float       best_t  = std::numeric_limits<float>::max();
  const float min_den = 1e-6f;

  for (size_t i = 0; i < portals.size(); ++i)
  {
    const Portal&    portal = portals[i];
    const glm::vec3& n      = portal.plane.normal;
    const float      den    = glm::dot(n, direction);
    if (std::fabs(den) < min_den)
      continue;
    else
    {
      const float t = (portal.plane.distance - glm::dot(n, origin)) / den;
      if (t >= 0.0f && t < best_t && qt::polygon_contains_point(portal.polygon, origin + t * direction))
      {
        best_t = t;
        best   = static_cast<int32_t>(i);
      }
    }
  }

  if (best >= 0 && distance_m)
    *distance_m = best_t;
  return best;
}

namespace
{
bool clip_polygon_keep_(const qt::Plane& plane, qt::Convex_polygon& polygon, bool keep_front)
{
  const qt::Polygon_class where = qt::classify_polygon(plane, polygon);
  if (keep_front)
  {
    if (where == qt::Polygon_class::Back)
      return false;

    if (where == qt::Polygon_class::Spanning)
      polygon = qt::split_polygon(plane, polygon).front;
    return polygon.vertices.size() >= 3;
  }

  if (where == qt::Polygon_class::Front)
    return false;

  if (where == qt::Polygon_class::Spanning)
    polygon = qt::split_polygon(plane, polygon).back;
  return polygon.vertices.size() >= 3;
}

void add_leaf_owner_(Fragment_& frag, int32_t leaf)
{
  if (frag.leaf_count >= 2)
    return;

  for (int i = 0; i < frag.leaf_count; ++i)
  {
    if (frag.leaves[i] == leaf)
      return;
  }
  frag.leaves[frag.leaf_count++] = leaf;
}

bool same_leaf_pair_(int32_t a0, int32_t b0, int32_t a1, int32_t b1)
{
  return (a0 == a1 && b0 == b1) || (a0 == b1 && b0 == a1);
}

glm::vec3 leaf_center_(const qt::Bsp_leaf_tree& tree, int32_t leaf)
{
  const qt::Bsp_leaf& info = tree.leaves[static_cast<size_t>(leaf)];
  return info.bounds.center();
}

void order_leaves_by_plane_(const qt::Bsp_leaf_tree& tree, Portal& portal)
{
  const float da = portal.plane.signed_distance(leaf_center_(tree, portal.leaf_a));
  const float db = portal.plane.signed_distance(leaf_center_(tree, portal.leaf_b));
  if (da < db)
    std::swap(portal.leaf_a, portal.leaf_b);
}

std::vector<Fragment_> clip_fragment_(const qt::Bsp_leaf_tree& tree, qt::Bsp_child at, Fragment_ frag, uint32_t depth)
{
  assert(depth <= c_max_clip_depth && "portal clip recursion exceeded debug limit");

  if (at.kind == qt::Bsp_child_kind::solid)
    return {};

  if (at.kind == qt::Bsp_child_kind::leaf)
  {
    add_leaf_owner_(frag, static_cast<int32_t>(at.index));
    return {frag};
  }

  const qt::Bsp_leaf_node& node  = tree.nodes[at.index];
  const qt::Plane&         plane = tree.planes[node.plane];
  const qt::Polygon_class  where = qt::classify_polygon(plane, frag.polygon);

  if (where == qt::Polygon_class::Front)
    return clip_fragment_(tree, node.front, frag, depth + 1);

  if (where == qt::Polygon_class::Back)
    return clip_fragment_(tree, node.back, frag, depth + 1);

  if (where == qt::Polygon_class::Spanning)
  {
    const qt::Polygon_split split = qt::split_polygon(plane, frag.polygon);
    std::vector<Fragment_> out;

    Fragment_ front_frag = frag;
    front_frag.polygon   = split.front;
    {
      const std::vector<Fragment_> front_list = clip_fragment_(tree, node.front, front_frag, depth + 1);
      out.insert(out.end(), front_list.begin(), front_list.end());
    }

    if (node.back.kind == qt::Bsp_child_kind::solid)
      return out;

    Fragment_ back_frag = frag;
    back_frag.polygon   = split.back;
    {
      const std::vector<Fragment_> back_list = clip_fragment_(tree, node.back, back_frag, depth + 1);
      out.insert(out.end(), back_list.begin(), back_list.end());
    }
    return out;
  }

  // On plane: send the same fragment down the front, then each survivor down the back. That is how a portal records
  // one leaf on each side of its own plane. On-plane matches classify_polygon (same epsilon as the leaf compiler).
  std::vector<Fragment_> front_list;
  if (node.front.kind == qt::Bsp_child_kind::leaf)
  {
    add_leaf_owner_(frag, static_cast<int32_t>(node.front.index));
    front_list.push_back(frag);
  }
  else
    front_list = clip_fragment_(tree, node.front, frag, depth + 1);

  if (front_list.empty())
    return {};

  if (node.back.kind == qt::Bsp_child_kind::solid)
    return front_list;

  std::vector<Fragment_> out;
  for (Fragment_& front_piece : front_list)
  {
    const std::vector<Fragment_> back_list = clip_fragment_(tree, node.back, front_piece, depth + 1);
    out.insert(out.end(), back_list.begin(), back_list.end());
  }
  return out;
}
} // namespace
