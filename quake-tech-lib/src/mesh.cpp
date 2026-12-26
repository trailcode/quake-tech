#include <geom/mesh.h> // lesson 02

namespace qt
{

std::vector<uint32_t> triangulate_fan(size_t vertex_count)
{
  std::vector<uint32_t> indices;
  if (vertex_count < 3)
    return indices;

  indices.reserve(3 * (vertex_count - 2));
  for (uint32_t i = 1; i + 1 < vertex_count; ++i)
  {
    indices.push_back(0);
    indices.push_back(i);
    indices.push_back(i + 1);
  }
  return indices;
}

namespace
{
glm::vec3 highlight_color_(const Convex_polygon& polygon, uint8_t highlight)
{
  if (highlight == c_mesh_highlight_node)
    return glm::mix(polygon.color, glm::vec3(1.0f, 0.9f, 0.1f), 0.85f);

  if (highlight == c_mesh_highlight_subtree)
    return glm::mix(polygon.color, glm::vec3(0.2f, 0.85f, 1.0f), 0.45f);

  return polygon.color;
}

uint8_t highlight_at_(const std::vector<uint8_t>& highlight, uint32_t index)
{
  if (index >= highlight.size())
    return c_mesh_highlight_none;

  return highlight[index];
}

void append_polygon_(Mesh& mesh, const Convex_polygon& polygon, const glm::vec3& color)
{
  const size_t n = polygon.vertices.size();
  if (n < 3)
    return;

  const glm::vec3 normal = polygon.normal();
  const uint32_t  base   = static_cast<uint32_t>(mesh.vertices.size());

  for (const glm::vec3& p : polygon.vertices)
  {
    Vertex v;
    v.position = p;
    v.color    = color;
    v.normal   = normal;
    mesh.vertices.push_back(v);
  }

  for (uint32_t index : triangulate_fan(n))
    mesh.triangle_indices.push_back(base + index);

  // Edge loop: (0,1), (1,2), ..., (n-1,0). Shared edges between polygons appear twice; fine for a viewer.
  for (uint32_t i = 0; i < n; ++i)
  {
    mesh.edge_indices.push_back(base + i);
    mesh.edge_indices.push_back(base + static_cast<uint32_t>((i + 1) % n));
  }
}
} // namespace

Mesh build_mesh(const std::vector<Convex_polygon>& polygons)
{
  Mesh mesh;
  for (const Convex_polygon& polygon : polygons)
    append_polygon_(mesh, polygon, polygon.color);

  return mesh;
}

Mesh build_mesh(const std::vector<Convex_polygon>& polygons, const std::vector<uint32_t>& order)
{
  return build_mesh(polygons, order, {});
}

Mesh build_mesh(const std::vector<Convex_polygon>& polygons, const std::vector<uint32_t>& order,
                const std::vector<uint8_t>& highlight)
{
  if (order.empty())
  {
    if (highlight.empty())
      return build_mesh(polygons);

    Mesh mesh;
    for (uint32_t i = 0; i < polygons.size(); ++i)
      append_polygon_(mesh, polygons[i], highlight_color_(polygons[i], highlight_at_(highlight, i)));

    return mesh;
  }

  Mesh mesh;
  for (uint32_t index : order)
  {
    if (index >= polygons.size())
      continue;

    append_polygon_(mesh, polygons[index], highlight_color_(polygons[index], highlight_at_(highlight, index)));
  }

  return mesh;
}

} // namespace qt
