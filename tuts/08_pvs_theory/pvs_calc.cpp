#include "pvs_calc.h"

#include <geom/plane.h>     // lesson 03
#include <pvs/encode_rle.h> // lesson 05

#include <algorithm>
#include <cassert>
#include <cmath>

namespace
{
void clear_bits_(std::vector<uint8_t>& row, size_t leaf_count) { row.assign(qt::pvs_row_bytes(leaf_count), 0); }

int32_t count_bits_(const std::vector<uint8_t>& row, size_t leaf_count)
{
  int32_t n = 0;
  for (size_t i = 0; i < leaf_count; ++i)
  {
    if (qt::pvs_get_bit(row, i))
      ++n;
  }
  return n;
}

// True when every point is on the back of `plane` or on it (nothing strictly in front).
bool entirely_back_or_on_(const qt::Plane& plane, const std::vector<glm::vec3>& points)
{
  for (const glm::vec3& p : points)
  {
    if (qt::classify_point(plane, p) == qt::Side::Front)
      return false;
  }
  return true;
}

// True when every point is on the front of `plane` or on it (nothing strictly in back).
bool entirely_front_or_on_(const qt::Plane& plane, const std::vector<glm::vec3>& points)
{
  for (const glm::vec3& p : points)
  {
    if (qt::classify_point(plane, p) == qt::Side::Back)
      return false;
  }
  return true;
}

Portal_vis make_one_way_(const qt::Portal& src, int32_t owner, int32_t neighbor, bool flip, int32_t source_index,
                         size_t leaf_count)
{
  Portal_vis out;
  out.points.reserve(src.polygon.vertices.size());
  if (flip)
  {
    for (size_t i = src.polygon.vertices.size(); i > 0; --i)
      out.points.push_back(src.polygon.vertices[i - 1]);
    out.plane = qt::flip_plane(src.plane);
  }
  else
  {
    out.points = src.polygon.vertices;
    out.plane  = src.plane;
  }
  out.owner_leaf    = owner;
  out.neighbor_leaf = neighbor;
  out.source_portal = source_index;
  clear_bits_(out.possible, leaf_count);
  clear_bits_(out.actual, leaf_count);
  return out;
}

// Plane through edge (a -> b) and point c. Returns false when the three points are nearly collinear.
bool plane_from_edge_point_(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, qt::Plane& out)
{
  const glm::vec3 n   = glm::cross(b - a, c - a);
  const float     len = glm::length(n);
  if (len < 1.0e-8f)
    return false;

  out = qt::plane_from_point_normal(a, n / len);
  return true;
}
} // namespace

Pvs_portals make_one_way_portals(const qt::Portal_set& set)
{
  Pvs_portals  out;
  const size_t leaf_count = set.by_leaf.size();
  out.by_leaf.resize(leaf_count);
  out.portals.reserve(set.portals.size() * 2);

  for (size_t pi = 0; pi < set.portals.size(); ++pi)
  {
    const qt::Portal& p = set.portals[pi];
    if (p.leaf_a < 0 || p.leaf_b < 0)
      continue;

    // leaf_a is on the front of p.plane, leaf_b on the back.
    // Owner on the back looking into the front: normal already points into neighbor leaf_a.
    {
      Portal_vis     one = make_one_way_(p, p.leaf_b, p.leaf_a, false, static_cast<int32_t>(pi), leaf_count);
      const uint32_t idx = static_cast<uint32_t>(out.portals.size());
      out.by_leaf[static_cast<size_t>(one.owner_leaf)].push_back(idx);
      out.portals.push_back(std::move(one));
    }
    // Owner on the front looking into the back: flip winding and plane so the normal points into leaf_b.
    {
      Portal_vis     one = make_one_way_(p, p.leaf_a, p.leaf_b, true, static_cast<int32_t>(pi), leaf_count);
      const uint32_t idx = static_cast<uint32_t>(out.portals.size());
      out.by_leaf[static_cast<size_t>(one.owner_leaf)].push_back(idx);
      out.portals.push_back(std::move(one));
    }
  }
  return out;
}

std::vector<qt::Plane> build_anti_penumbra(const Portal_vis& source, const Portal_vis& target)
{
  std::vector<qt::Plane> planes;
  if (source.points.size() < 3 || target.points.size() < 3)
    return planes;

  const size_t sn = source.points.size();
  for (size_t i = 0; i < sn; ++i)
  {
    const glm::vec3& a = source.points[i];
    const glm::vec3& b = source.points[(i + 1) % sn];
    for (const glm::vec3& c : target.points)
    {
      qt::Plane cand;
      if (!plane_from_edge_point_(a, b, c, cand))
        continue;

      // Orient so the rest of the source lies on the back (or on): the anti-penumbra keeps the front half-space.
      bool source_has_front = false;
      bool source_has_back  = false;
      for (const glm::vec3& p : source.points)
        if (const qt::Side s = qt::classify_point(cand, p); s == qt::Side::Front)
          source_has_front = true;
        else if (s == qt::Side::Back)
          source_has_back = true;
      if (source_has_front && source_has_back)
        continue; // source straddles: not a separating plane from this edge

      if (source_has_front)
        cand = qt::flip_plane(cand);

      // After orientation, source is entirely back/on. Target must be entirely front/on (and not all on).
      if (!entirely_back_or_on_(cand, source.points))
        continue;

      if (!entirely_front_or_on_(cand, target.points))
        continue;

      bool target_has_front = false;
      for (const glm::vec3& p : target.points)
      {
        if (qt::classify_point(cand, p) == qt::Side::Front)
        {
          target_has_front = true;
          break;
        }
      }
      if (!target_has_front)
        continue;

      planes.push_back(cand);
    }
  }
  return planes;
}

void initial_portal_vis(Pvs_portals& portals)
{
  const size_t leaf_count = portals.by_leaf.size();
  for (Portal_vis& p : portals.portals)
  {
    clear_bits_(p.possible, leaf_count);
    if (p.neighbor_leaf >= 0 && static_cast<size_t>(p.neighbor_leaf) < leaf_count)
      qt::pvs_set_bit(p.possible, static_cast<size_t>(p.neighbor_leaf));

    for (const Portal_vis& q : portals.portals)
    {
      // Reject only when one portal lies entirely behind the other (nothing in front).
      // Mutual front-facing means we see q from its front, so the leaf beyond that opening is
      // q.owner_leaf (back side). q.neighbor_leaf is also marked: harmless and keeps the filter
      // reject-only. Co-directional doorway chains need the owner bit; without it the far room
      // never enters possible and the unclipped flood cannot reach it.
      if (entirely_back_or_on_(p.plane, q.points))
        continue;

      if (entirely_back_or_on_(q.plane, p.points))
        continue;

      if (q.owner_leaf >= 0 && static_cast<size_t>(q.owner_leaf) < leaf_count)
        qt::pvs_set_bit(p.possible, static_cast<size_t>(q.owner_leaf));

      if (q.neighbor_leaf >= 0 && static_cast<size_t>(q.neighbor_leaf) < leaf_count)
        qt::pvs_set_bit(p.possible, static_cast<size_t>(q.neighbor_leaf));
    }
    p.might_see_count = count_bits_(p.possible, leaf_count);
  }
}

void flood_portal_vis_skeleton(Pvs_portals& portals)
{
  const size_t leaf_count = portals.by_leaf.size();
  for (size_t pi = 0; pi < portals.portals.size(); ++pi)
  {
    Portal_vis& src = portals.portals[pi];
    clear_bits_(src.actual, leaf_count);
    src.status = Portal_vis_status::Working;

    if (src.neighbor_leaf < 0 || static_cast<size_t>(src.neighbor_leaf) >= leaf_count)
    {
      src.status = Portal_vis_status::Done;
      continue;
    }

    qt::pvs_set_bit(src.actual, static_cast<size_t>(src.neighbor_leaf));

    std::vector<uint32_t> stack;
    stack.push_back(static_cast<uint32_t>(src.neighbor_leaf));

    while (!stack.empty())
    {
      const uint32_t leaf = stack.back();
      stack.pop_back();
      if (leaf >= portals.by_leaf.size())
        continue;

      for (uint32_t qi : portals.by_leaf[leaf])
      {
        const Portal_vis& q = portals.portals[qi];
        if (q.neighbor_leaf < 0 || static_cast<size_t>(q.neighbor_leaf) >= leaf_count)
          continue;

        if (!qt::pvs_get_bit(src.possible, static_cast<size_t>(q.neighbor_leaf)))
          continue;

        if (qt::pvs_get_bit(src.actual, static_cast<size_t>(q.neighbor_leaf)))
          continue;

        qt::pvs_set_bit(src.actual, static_cast<size_t>(q.neighbor_leaf));
        stack.push_back(static_cast<uint32_t>(q.neighbor_leaf));
      }
    }

    src.status = Portal_vis_status::Done;
  }
}

void calculate_pvs(Pvs_portals& portals)
{
  initial_portal_vis(portals);
  flood_portal_vis_skeleton(portals);
}

qt::Pvs_set pvs_from_portal_vis(const Pvs_portals& portals, size_t leaf_count)
{
  qt::Pvs_set out;
  out.leaf_count = leaf_count;
  if (leaf_count == 0)
    return out;

  const size_t stride = qt::pvs_row_bytes(leaf_count);
  out.bits.assign(stride * leaf_count, 0);

  for (size_t leaf = 0; leaf < leaf_count; ++leaf)
  {
    uint8_t*             row = out.bits.data() + leaf * stride;
    std::vector<uint8_t> tmp(row, row + stride);
    qt::pvs_set_bit(tmp, leaf); // a leaf always sees itself
    if (leaf < portals.by_leaf.size())
    {
      for (uint32_t pi : portals.by_leaf[leaf])
      {
        const Portal_vis& p = portals.portals[pi];
        for (size_t j = 0; j < leaf_count; ++j)
        {
          if (qt::pvs_get_bit(p.actual, j))
            qt::pvs_set_bit(tmp, j);
        }
      }
    }
    std::copy(tmp.begin(), tmp.end(), row);
  }
  return out;
}
