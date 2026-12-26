#include "portal_build.h"

#include <cmath>
#include <limits>

namespace
{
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

int32_t pick_portal(const std::vector<Portal>& portals, const glm::vec3& origin, const glm::vec3& direction,
                    float* distance_m)
{
  int32_t     best   = -1;
  float       best_t = std::numeric_limits<float>::max();
  const float min_den = 1e-6f;

  for (size_t i = 0; i < portals.size(); ++i)
  {
    const Portal&       portal = portals[i];
    const glm::vec3&    n      = portal.plane.normal;
    const float         den    = glm::dot(n, direction);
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
