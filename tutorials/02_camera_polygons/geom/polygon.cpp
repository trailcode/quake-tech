#include <geom/polygon.h>

#include <cassert>
#include <cstddef>

glm::vec3 Convex_polygon::normal() const
{
  assert(vertices.size() >= 3 && "Convex_polygon needs at least three vertices");
  const glm::vec3 e1 = vertices[1] - vertices[0];
  const glm::vec3 e2 = vertices[2] - vertices[0];
  const glm::vec3 n  = glm::cross(e1, e2);
  assert(glm::dot(n, n) > 0.0f && "Convex_polygon's first three vertices are collinear");
  return glm::normalize(n);
}

float Convex_polygon::area() const
{
  float area = 0.0f;
  for (size_t i = 1; i + 1 < vertices.size(); ++i)
  {
    const glm::vec3 e1 = vertices[i] - vertices[0];
    const glm::vec3 e2 = vertices[i + 1] - vertices[0];
    area += 0.5f * glm::length(glm::cross(e1, e2));
  }
  return area;
}
