#include <geom/polygon.h> // lesson 02

#include <cassert>

namespace
{
// Newell sum: its direction is the polygon normal (counterclockwise = toward the viewer) and
// its length is twice the polygon area.
glm::vec3 newell_sum_(const std::vector<glm::vec3>& verts);
} // namespace

glm::vec3 Convex_polygon::normal() const
{
  assert(vertices.size() >= 3 && "Convex_polygon needs at least three vertices");
  const glm::vec3 n = newell_sum_(vertices);
  assert(glm::dot(n, n) > 0.0f && "Convex_polygon has zero area");
  return glm::normalize(n);
}

float Convex_polygon::area() const
{
  if (vertices.size() < 3)
    return 0.0f;

  return 0.5f * glm::length(newell_sum_(vertices));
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

namespace
{
glm::vec3 newell_sum_(const std::vector<glm::vec3>& verts)
{
  // Evaluate relative to the centroid. Absolute coordinates a few hundred meters out lose the low bits of
  // terms such as (a.z + b.z), and an axis-aligned wall then gets a slightly tilted normal. A BSP split by
  // that plane shaves a sliver off the neighboring face.
  glm::vec3 centroid(0.0f);
  for (const glm::vec3& v : verts)
    centroid += v;
  centroid /= static_cast<float>(verts.size());

  glm::vec3    n(0.0f);
  const size_t count = verts.size();
  for (size_t i = 0; i < count; ++i)
  {
    const glm::vec3 a = verts[i] - centroid;
    const glm::vec3 b = verts[(i + 1) % count] - centroid;
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
  }
  return n;
}
} // namespace
