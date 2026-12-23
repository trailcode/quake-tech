#include <geom/polygon.h>

#include <cassert>

glm::vec3 Convex_polygon::normal() const
{
  assert(vertices.size() >= 3 && "Convex_polygon needs at least three vertices");
  const glm::vec3 e1 = vertices[1] - vertices[0];
  const glm::vec3 e2 = vertices[2] - vertices[0];
  const glm::vec3 n  = glm::cross(e1, e2);
  assert(glm::dot(n, n) > 0.0f && "Convex_polygon's first three vertices are collinear");
  return glm::normalize(n);
}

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

Mesh build_mesh(const std::vector<Convex_polygon>& polygons)
{
  Mesh mesh;

  for (const Convex_polygon& polygon : polygons)
  {
    const size_t n = polygon.vertices.size();
    if (n < 3)
      continue;

    const glm::vec3 normal = polygon.normal();
    const uint32_t  base   = static_cast<uint32_t>(mesh.vertices.size());

    for (const glm::vec3& p : polygon.vertices)
    {
      Vertex v;
      v.position = p;
      v.color    = polygon.color;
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

  return mesh;
}
