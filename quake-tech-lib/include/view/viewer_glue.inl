// Template implementations for viewer_glue.h (included only from that header).

#include <algorithm>
#include <cmath>

namespace qt
{

namespace view
{

template <typename Tree>
std::vector<Convex_polygon> polygons_in_bsp_order(const Tree& tree, const std::vector<uint32_t>& order)
{
  std::vector<Convex_polygon> out;
  out.reserve(order.size());
  for (uint32_t index : order)
    out.push_back(tree.polygons[index]);
  return out;
}

template <typename Tree>
void tint_bsp_node_highlight(const Tree& tree, const std::vector<uint32_t>& order, int32_t node,
                             std::vector<Convex_polygon>& shown)
{
  const std::vector<int32_t> owners  = bsp_polygon_owners(tree);
  const std::vector<uint8_t> subtree = bsp_subtree_nodes(tree, node);
  for (size_t i = 0; i < order.size() && i < shown.size(); ++i)
    if (const int32_t owner = owners[order[i]]; owner == node)
      shown[i].color = glm::mix(shown[i].color, glm::vec3(1.0f, 0.9f, 0.1f), 0.85f);
    else if (owner >= 0 && subtree[static_cast<size_t>(owner)])
      shown[i].color = glm::mix(shown[i].color, glm::vec3(0.2f, 0.85f, 1.0f), 0.45f);
}

template <typename Tree>
glm::vec3 slide_move_solid(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius)
{
  constexpr float c_slide_step_m = 0.10f;
  glm::vec3       position       = from;
  for (int axis = 0; axis < 3; ++axis)
    if (const float delta = wanted[axis] - from[axis]; delta != 0.0f)
    {
      const int   steps = std::max(1, static_cast<int>(std::ceil(std::fabs(delta) / c_slide_step_m)));
      const float step  = delta / static_cast<float>(steps);
      for (int i = 0; i < steps; ++i)
      {
        glm::vec3 next = position;
        next[axis] += step;
        const Aabb      standing = player_standing_aabb(next);
        const glm::vec3 center   = standing.center();
        glm::vec3       half     = standing.half_extent();
        half.x                   = radius;
        half.y                   = radius;
        if (bsp_aabb_overlaps_solid(tree, aabb_from_center_half(center, half)))
          break;
        else
          position = next;
      }
    }
  return position;
}

} // namespace view

} // namespace qt
