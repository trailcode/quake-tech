#include "bsp_query_leaf.h"

#include <geom/plane.h> // lesson 03

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace
{
constexpr float c_aabb_touch_m = 0.001f;

bool aabb_overlaps_solid_(const std::vector<qt::Convex_polygon>& polygons, bool center_solid, const glm::vec3& mins,
                          const glm::vec3& maxs);
void collect_leaves_back_to_front_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& eye,
                                   std::vector<uint32_t>& order);
Bsp_child find_leaf_child_(const Bsp_leaf_tree& tree, const glm::vec3& point);
bool leaf_segment_blocked_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& a, const glm::vec3& b);
} // namespace

int32_t bsp_find_leaf(const Bsp_leaf_tree& tree, const glm::vec3& point)
{
  const Bsp_child child = find_leaf_child_(tree, point);
  return (child.kind == Bsp_child_kind::leaf) ? static_cast<int32_t>(child.index) : -1;
}

bool classify_point_solid(const Bsp_leaf_tree& tree, const glm::vec3& point)
{
  return find_leaf_child_(tree, point).kind == Bsp_child_kind::solid;
}

bool line_of_sight_clear(const Bsp_leaf_tree& tree, const glm::vec3& a, const glm::vec3& b)
{
  return !leaf_segment_blocked_(tree, tree.root, a, b);
}

bool bsp_aabb_overlaps_solid(const Bsp_leaf_tree& tree, const glm::vec3& mins, const glm::vec3& maxs)
{
  return aabb_overlaps_solid_(tree.polygons, classify_point_solid(tree, 0.5f * (mins + maxs)), mins, maxs);
}

void bsp_leaves_back_to_front(const Bsp_leaf_tree& tree, const glm::vec3& eye, std::vector<uint32_t>& order)
{
  order.clear();
  collect_leaves_back_to_front_(tree, tree.root, eye, order);
}

namespace
{
bool axis_separates_(const qt::Convex_polygon& poly, const glm::vec3& mins, const glm::vec3& maxs, const glm::vec3& axis)
{
  const float len2 = glm::dot(axis, axis);
  if (len2 < 1.0e-12f)
    return false;

  float p0 = glm::dot(poly.vertices[0], axis);
  float p1 = p0;
  for (size_t i = 1; i < poly.vertices.size(); ++i)
  {
    const float d = glm::dot(poly.vertices[i], axis);
    p0            = std::min(p0, d);
    p1            = std::max(p1, d);
  }

  const glm::vec3 center = 0.5f * (mins + maxs);
  const glm::vec3 extent = 0.5f * (maxs - mins);
  const float     radius = extent.x * std::fabs(axis.x) + extent.y * std::fabs(axis.y) + extent.z * std::fabs(axis.z);
  const float     c      = glm::dot(center, axis);
  const float     gap    = c_aabb_touch_m * std::sqrt(len2);
  return p1 <= (c - radius) + gap || (c + radius) <= p0 + gap;
}

bool polygon_overlaps_aabb_(const qt::Convex_polygon& poly, const glm::vec3& mins, const glm::vec3& maxs)
{
  if (poly.vertices.size() < 3)
    return false;

  glm::vec3 plo = poly.vertices[0];
  glm::vec3 phi = plo;
  for (const glm::vec3& v : poly.vertices)
  {
    plo = glm::min(plo, v);
    phi = glm::max(phi, v);
  }
  if (phi.x <= mins.x + c_aabb_touch_m || plo.x >= maxs.x - c_aabb_touch_m || phi.y <= mins.y + c_aabb_touch_m ||
      plo.y >= maxs.y - c_aabb_touch_m || phi.z <= mins.z + c_aabb_touch_m || plo.z >= maxs.z - c_aabb_touch_m)
    return false;

  const glm::vec3 box_axes[3] = {glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)};
  for (const glm::vec3& axis : box_axes)
  {
    if (axis_separates_(poly, mins, maxs, axis))
      return false;
  }
  if (axis_separates_(poly, mins, maxs, poly.normal()))
    return false;

  for (size_t i = 0; i < poly.vertices.size(); ++i)
  {
    const glm::vec3 edge = poly.vertices[(i + 1) % poly.vertices.size()] - poly.vertices[i];
    for (const glm::vec3& axis : box_axes)
    {
      if (axis_separates_(poly, mins, maxs, glm::cross(edge, axis)))
        return false;
    }
  }
  return true;
}

bool aabb_overlaps_solid_(const std::vector<qt::Convex_polygon>& polygons, bool center_solid, const glm::vec3& mins,
                          const glm::vec3& maxs)
{
  if (center_solid)
    return true;

  for (const qt::Convex_polygon& poly : polygons)
  {
    if (polygon_overlaps_aabb_(poly, mins, maxs))
      return true;
  }
  return false;
}

void collect_leaves_back_to_front_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& eye,
                                   std::vector<uint32_t>& order)
{
  if (child.kind == Bsp_child_kind::solid)
    return;

  if (child.kind == Bsp_child_kind::leaf)
  {
    order.push_back(child.index);
    return;
  }

  const Bsp_leaf_node& node      = tree.nodes[child.index];
  const qt::Plane&         plane     = tree.planes[node.plane];
  const bool           eye_front = plane.signed_distance(eye) >= 0.0f;
  const Bsp_child&     far_side  = eye_front ? node.back : node.front;
  const Bsp_child&     near_side = eye_front ? node.front : node.back;
  collect_leaves_back_to_front_(tree, far_side, eye, order);
  collect_leaves_back_to_front_(tree, near_side, eye, order);
}

Bsp_child find_leaf_child_(const Bsp_leaf_tree& tree, const glm::vec3& point)
{
  Bsp_child child = tree.root;
  while (child.kind == Bsp_child_kind::node)
  {
    const Bsp_leaf_node& node  = tree.nodes[child.index];
    const qt::Plane&         plane = tree.planes[node.plane];
    child = (qt::classify_point(plane, point) == qt::Side::Back) ? node.back : node.front;
  }
  return child;
}

bool segment_hits_face_(const qt::Convex_polygon& face, const glm::vec3& a, const glm::vec3& b)
{
  const qt::Plane plane        = qt::plane_from_polygon(face);
  const float da           = plane.signed_distance(a);
  const float db           = plane.signed_distance(b);
  const bool  wholly_front = da > qt::c_plane_epsilon && db > qt::c_plane_epsilon;
  const bool  wholly_back  = da < -qt::c_plane_epsilon && db < -qt::c_plane_epsilon;
  const bool  in_plane     = std::fabs(da) <= qt::c_plane_epsilon && std::fabs(db) <= qt::c_plane_epsilon;
  const bool  crosses      = !(wholly_front || wholly_back || in_plane);
  if (crosses)
  {
    const float t = da / (da - db);
    return qt::polygon_contains_point(face, a + t * (b - a));
  }

  return false;
}

bool leaf_segment_blocked_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& a, const glm::vec3& b)
{
  if (child.kind == Bsp_child_kind::solid)
    return true;

  if (child.kind == Bsp_child_kind::leaf)
  {
    const Bsp_leaf& leaf = tree.leaves[child.index];
    for (uint32_t k = 0; k < leaf.polygon_count; ++k)
    {
      if (segment_hits_face_(tree.polygons[leaf.first_polygon + k], a, b))
        return true;
    }
    return false;
  }

  const Bsp_leaf_node& node  = tree.nodes[child.index];
  const qt::Plane&         plane = tree.planes[node.plane];
  const float          da    = plane.signed_distance(a);
  const float          db    = plane.signed_distance(b);

  if (da >= -qt::c_plane_epsilon && db >= -qt::c_plane_epsilon)
    return leaf_segment_blocked_(tree, node.front, a, b);

  if (da <= qt::c_plane_epsilon && db <= qt::c_plane_epsilon)
    return leaf_segment_blocked_(tree, node.back, a, b);

  const float     t   = da / (da - db);
  const glm::vec3 mid = a + t * (b - a);
  if (da > 0.0f)
    return leaf_segment_blocked_(tree, node.front, a, mid) || leaf_segment_blocked_(tree, node.back, mid, b);

  return leaf_segment_blocked_(tree, node.back, a, mid) || leaf_segment_blocked_(tree, node.front, mid, b);
}
} // namespace
