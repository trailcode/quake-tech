#include <bsp/leaf_tree.h> // lesson 05

#include <cassert>

namespace qt
{

void bsp_leaf_set_bounds(Bsp_leaf& leaf, const std::vector<Convex_polygon>& polygons)
{
  assert(static_cast<size_t>(leaf.first_polygon) + leaf.polygon_count <= polygons.size());

  if (leaf.polygon_count == 0)
  {
    leaf.bounds_min = glm::vec3(0.0f);
    leaf.bounds_max = glm::vec3(0.0f);
    return;
  }

  glm::vec3 lo = polygons[leaf.first_polygon].vertices[0];
  glm::vec3 hi = lo;
  for (uint32_t k = 0; k < leaf.polygon_count; ++k)
  {
    for (const glm::vec3& v : polygons[leaf.first_polygon + k].vertices)
    {
      lo = glm::min(lo, v);
      hi = glm::max(hi, v);
    }
  }
  leaf.bounds_min = lo;
  leaf.bounds_max = hi;
}

} // namespace qt
