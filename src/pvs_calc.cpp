#include "pvs_calc.h"

#include <geom/plane.h>
#include <geom/polygon.h>
#include <pvs/encode_rle.h>

#include <algorithm>
#include <cassert>
#include <chrono>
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

Portal_vis make_one_way_(const qt::Portal& src, int32_t owner, int32_t neighbor, bool flip, int32_t source_index, size_t leaf_count)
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

constexpr uint32_t c_max_vis_depth = 256;

bool clip_winding_to_planes_(std::vector<glm::vec3>& points, const std::vector<qt::Plane>& planes, bool keep_front)
{
  for (const qt::Plane& plane : planes)
  {
    if (!clip_portal_points(points, plane, keep_front))
      return false;
  }
  return points.size() >= 3;
}

bool possible_has_unmarked_(const std::vector<uint8_t>& might, const Portal_vis& root, size_t leaf_count)
{
  for (size_t i = 0; i < leaf_count; ++i)
  {
    if (qt::pvs_get_bit(might, i) && !qt::pvs_get_bit(root.actual, i))
      return true;
  }
  return false;
}

// Recurse into `leaf`. `view_points` is the root portal, clipped to the back of each opening crossed.
// `pass_points` is the opening we entered `leaf` through. Separators come from view and pass and clip the
// next portal. Clipping that next portal to separators built from itself is a no-op, so a stair of
// coplanar steps would otherwise enumerate every path. `might` starts as the root portal's possible row
// and is intersected with each crossed portal's possible row.
void recurse_portal_vis_(Pvs_portals& portals, Portal_vis& root, const std::vector<uint8_t>& might,
                         const std::vector<glm::vec3>& view_points, const std::vector<glm::vec3>& pass_points,
                         const qt::Plane& pass_plane, bool has_pass, int32_t pass_opening, uint32_t leaf,
                         std::vector<uint8_t>& in_stack, uint32_t depth)
{
  assert(depth <= c_max_vis_depth && "portal vis recursion exceeded debug limit");
  const size_t leaf_count = portals.by_leaf.size();
  if (leaf >= leaf_count)
    return;

  qt::pvs_set_bit(root.actual, leaf);
  // Nothing left in the cheap filter that is still unmarked: further clipping cannot add leaves.
  if (!possible_has_unmarked_(might, root, leaf_count))
    return;

  for (uint32_t qi : portals.by_leaf[leaf])
  {
    if (qi >= portals.portals.size() || in_stack[qi])
      continue;

    const Portal_vis& target = portals.portals[qi];
    if (target.neighbor_leaf < 0 || static_cast<size_t>(target.neighbor_leaf) >= leaf_count)
      continue;

    // Looking back through the same two-sided opening cannot see anything new.
    if (pass_opening >= 0 && target.source_portal == pass_opening)
      continue;

    if (!qt::pvs_get_bit(might, static_cast<size_t>(target.neighbor_leaf)))
      continue;

    // Working copy of the target; master points stay untouched.
    std::vector<glm::vec3> clipped = target.points;
    if (!clip_portal_points(clipped, pass_plane, true))
      continue;

    // A target that lies on the pass plane is beside this opening, not beyond it.
    bool any_front = false;
    for (const glm::vec3& point : clipped)
    {
      if (qt::classify_point(pass_plane, point) == qt::Side::Front)
      {
        any_front = true;
        break;
      }
    }
    if (!any_front)
      continue;

    // The viewer must sit behind the target portal. Keep only that part of the root winding.
    std::vector<glm::vec3> clipped_view = view_points;
    if (!clip_portal_points(clipped_view, target.plane, false))
      continue;

    if (has_pass)
    {
      Portal_vis view_vis;
      view_vis.points = clipped_view;
      Portal_vis pass_vis;
      pass_vis.points = pass_points;
      pass_vis.plane  = pass_plane;

      // Source, pass, target: keep the target on the pass side of the separators.
      const std::vector<qt::Plane> forward = build_anti_penumbra(view_vis, pass_vis);
      if (!clip_winding_to_planes_(clipped, forward, true))
        continue;

      // Pass, source, target: the other family of separators, target kept on the far side of the pass.
      const std::vector<qt::Plane> reverse = build_anti_penumbra(pass_vis, view_vis);
      if (!clip_winding_to_planes_(clipped, reverse, false))
        continue;
    }

    std::vector<uint8_t> more = might;
    for (size_t b = 0; b < more.size() && b < target.possible.size(); ++b)
      more[b] = static_cast<uint8_t>(more[b] & target.possible[b]);

    in_stack[qi] = 1;
    recurse_portal_vis_(portals, root, more, clipped_view, clipped, target.plane, true, target.source_portal,
                        static_cast<uint32_t>(target.neighbor_leaf), in_stack, depth + 1);
    in_stack[qi] = 0;
  }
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

void append_separating_planes_(const std::vector<glm::vec3>& edge_pts, const std::vector<glm::vec3>& far_pts,
                               const std::vector<glm::vec3>& back_side, const std::vector<glm::vec3>& front_side,
                               std::vector<qt::Plane>& planes)
{
  const size_t n = edge_pts.size();
  for (size_t i = 0; i < n; ++i)
  {
    const glm::vec3& a = edge_pts[i];
    const glm::vec3& b = edge_pts[(i + 1) % n];
    for (const glm::vec3& c : far_pts)
    {
      qt::Plane cand;
      if (!plane_from_edge_point_(a, b, c, cand))
        continue;

      // Orient so back_side lies on the back (or on): the anti-penumbra keeps the front half-space.
      bool has_front = false;
      bool has_back  = false;
      for (const glm::vec3& p : back_side)
        if (const qt::Side s = qt::classify_point(cand, p); s == qt::Side::Front)
          has_front = true;
        else if (s == qt::Side::Back)
          has_back = true;
      if (has_front && has_back)
        continue;

      if (has_front)
        cand = qt::flip_plane(cand);

      if (!entirely_back_or_on_(cand, back_side))
        continue;

      if (!entirely_front_or_on_(cand, front_side))
        continue;

      bool front_has_front = false;
      for (const glm::vec3& p : front_side)
      {
        if (qt::classify_point(cand, p) == qt::Side::Front)
        {
          front_has_front = true;
          break;
        }
      }
      if (!front_has_front)
        continue;

      planes.push_back(cand);
    }
  }
}

std::vector<qt::Plane> build_anti_penumbra(const Portal_vis& source, const Portal_vis& target)
{
  std::vector<qt::Plane> planes;
  if (source.points.size() < 3 || target.points.size() < 3)
    return planes;

  // Source edges x target vertices, and target edges x source vertices (both bound the passage).
  append_separating_planes_(source.points, target.points, source.points, target.points, planes);
  append_separating_planes_(target.points, source.points, source.points, target.points, planes);
  return planes;
}

bool clip_portal_points(std::vector<glm::vec3>& points, const qt::Plane& plane, bool keep_front)
{
  if (points.size() < 3)
    return false;

  qt::Convex_polygon poly;
  poly.vertices             = points;
  const qt::Polygon_class where = qt::classify_polygon(plane, poly);
  if (keep_front)
  {
    if (where == qt::Polygon_class::Back)
    {
      points.clear();
      return false;
    }

    if (where == qt::Polygon_class::Spanning)
      poly = qt::split_polygon(plane, poly).front;
  }
  else
  {
    if (where == qt::Polygon_class::Front)
    {
      points.clear();
      return false;
    }

    if (where == qt::Polygon_class::Spanning)
      poly = qt::split_polygon(plane, poly).back;
  }

  points = std::move(poly.vertices);
  if (points.size() < 3)
  {
    points.clear();
    return false;
  }

  return true;
}

bool clip_to_anti_penumbra(std::vector<glm::vec3>& points, const std::vector<qt::Plane>& planes)
{
  for (const qt::Plane& pl : planes)
  {
    if (!clip_portal_points(points, pl, true))
      return false;
  }
  return points.size() >= 3;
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

void calc_portal_vis(Pvs_portals& portals, size_t source_index)
{
  assert(source_index < portals.portals.size());
  Portal_vis&  src        = portals.portals[source_index];
  const size_t leaf_count = portals.by_leaf.size();
  clear_bits_(src.actual, leaf_count);
  src.status = Portal_vis_status::Working;

  if (src.neighbor_leaf < 0 || static_cast<size_t>(src.neighbor_leaf) >= leaf_count)
  {
    src.status = Portal_vis_status::Done;
    return;
  }

  std::vector<uint8_t> in_stack(portals.portals.size(), 0);
  in_stack[source_index] = 1;
  // Working copies; master points stay untouched. The first hop has no earlier pass, so separators start
  // on the next portal.
  const std::vector<uint8_t> might = src.possible;
  recurse_portal_vis_(portals, src, might, src.points, src.points, src.plane, false, src.source_portal,
                      static_cast<uint32_t>(src.neighbor_leaf), in_stack, 1);
  src.status = Portal_vis_status::Done;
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

Pvs_calc_stats calculate_pvs(Pvs_portals& portals, const Pvs_progress_fn& progress)
{
  Pvs_calc_stats stats;
  stats.portals_total = portals.portals.size();
  const auto t0       = std::chrono::steady_clock::now();

  initial_portal_vis(portals);

  for (size_t pi = 0; pi < portals.portals.size(); ++pi)
  {
    calc_portal_vis(portals, pi);
    ++stats.portals_processed;
    if (progress)
    {
      Pvs_progress p;
      p.portals_done  = stats.portals_processed;
      p.portals_total = stats.portals_total;
      if (!progress(p))
      {
        stats.cancelled = true;
        break;
      }
    }
  }

  const auto t1 = std::chrono::steady_clock::now();
  stats.seconds = std::chrono::duration<double>(t1 - t0).count();
  return stats;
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

Pvs_leaf_output write_leaf_pvs(const Pvs_portals& portals, size_t leaf_count)
{
  Pvs_leaf_output out;
  out.decoded = pvs_from_portal_vis(portals, leaf_count);
  out.rle_offsets.assign(leaf_count + 1, 0);
  if (leaf_count == 0)
    return out;

  const size_t stride = qt::pvs_row_bytes(leaf_count);
  for (size_t leaf = 0; leaf < leaf_count; ++leaf)
  {
    out.rle_offsets[leaf]        = out.rle.size();
    const uint8_t*       row_ptr = out.decoded.bits.data() + leaf * stride;
    std::vector<uint8_t> row(row_ptr, row_ptr + stride);
    std::vector<uint8_t> encoded;
    qt::pvs_encode_rle(row, encoded);
    out.rle.insert(out.rle.end(), encoded.begin(), encoded.end());
  }
  out.rle_offsets[leaf_count] = out.rle.size();
  return out;
}
