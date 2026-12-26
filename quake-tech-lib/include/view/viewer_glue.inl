// Template implementations for viewer_glue.h (included only from that header).

#include <algorithm>
#include <cmath>

namespace qt
{

namespace view
{

template <typename Tree>
void fill_bsp_node_highlight(const Tree& tree, int32_t node, std::vector<uint8_t>& highlight)
{
  highlight.assign(tree.polygons.size(), c_mesh_highlight_none);
  if (node < 0)
    return;

  const std::vector<int32_t> owners  = bsp_polygon_owners(tree);
  const std::vector<uint8_t> subtree = bsp_subtree_nodes(tree, node);
  for (size_t i = 0; i < tree.polygons.size() && i < owners.size(); ++i)
    if (const int32_t owner = owners[i]; owner == node)
      highlight[i] = c_mesh_highlight_node;
    else if (owner >= 0 && static_cast<size_t>(owner) < subtree.size() && subtree[static_cast<size_t>(owner)])
      highlight[i] = c_mesh_highlight_subtree;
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
