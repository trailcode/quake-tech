#include <bsp/pick.h> // lesson 04

#include <geom/plane.h> // lesson 03

#include <cassert>
#include <limits>

namespace qt
{

namespace
{
// A ray must run against the normal by at least this much (cosine) to count as hitting the front.
constexpr float c_min_facing = 1e-6f;

int32_t owner_node_(const Bsp_tree& tree, size_t polygon_index);
} // namespace

Bsp_pick_ray bsp_screen_ray(const glm::mat4& view_proj, float ndc_x, float ndc_y)
{
  const glm::mat4 inverse = glm::inverse(view_proj);
  const glm::vec4 near_h  = inverse * glm::vec4(ndc_x, ndc_y, 0.0f, 1.0f);
  const glm::vec4 far_h   = inverse * glm::vec4(ndc_x, ndc_y, 1.0f, 1.0f);
  const glm::vec3 near_p  = glm::vec3(near_h) / near_h.w;
  const glm::vec3 far_p   = glm::vec3(far_h) / far_h.w;

  Bsp_pick_ray ray;
  ray.origin    = near_p;
  ray.direction = glm::normalize(far_p - near_p);
  return ray;
}

namespace
{

Bsp_pick pick_polygon_range_(const Convex_polygon* polygons, size_t count, const Bsp_pick_ray& ray)
{
  Bsp_pick best;
  float    best_t = std::numeric_limits<float>::max();

  for (size_t i = 0; i < count; ++i)
  {
    const Convex_polygon& polygon = polygons[i];
    const glm::vec3       normal  = polygon.normal();
    const float           facing  = glm::dot(normal, ray.direction);
    if (facing < -c_min_facing)
    {
      const float t = (glm::dot(normal, polygon.vertices[0]) - glm::dot(normal, ray.origin)) / facing;
      if (t >= 0.0f && t < best_t && polygon_contains_point(polygon, ray.origin + t * ray.direction))
      {
        best_t       = t;
        best.polygon = static_cast<int32_t>(i);
      }
    }
  }

  if (best.polygon >= 0)
    best.distance_m = best_t;
  return best;
}

} // namespace

Bsp_pick pick_polygon_list(const std::vector<Convex_polygon>& polygons, const Bsp_pick_ray& ray)
{
  if (polygons.empty())
    return {};

  Bsp_pick best = pick_polygon_range_(polygons.data(), polygons.size(), ray);
  best.node       = -1;
  return best;
}

Bsp_pick bsp_pick_polygon(const Bsp_tree& tree, const Bsp_pick_ray& ray)
{
  Bsp_pick best = pick_polygon_range_(tree.polygons.data(), tree.polygons.size(), ray);
  if (best.polygon >= 0)
    best.node = owner_node_(tree, static_cast<size_t>(best.polygon));
  return best;
}

namespace
{
// The node whose polygon range holds `polygon_index` (the ranges tile tree.polygons, see validate_bsp_node).
int32_t owner_node_(const Bsp_tree& tree, size_t polygon_index)
{
  for (size_t n = 0; n < tree.nodes.size(); ++n)
    if (const Bsp_node& node = tree.nodes[n];
        polygon_index >= node.first_polygon && polygon_index < static_cast<size_t>(node.first_polygon) + node.polygon_count)
      return static_cast<int32_t>(n);

  assert(false && "every polygon belongs to a node");
  return -1;
}
} // namespace

} // namespace qt
