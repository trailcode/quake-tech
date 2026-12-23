#include <geom/polygon.h>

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

namespace
{
glm::vec3 newell_sum_(const std::vector<glm::vec3>& verts)
{
  glm::vec3    n(0.0f);
  const size_t count = verts.size();
  for (size_t i = 0; i < count; ++i)
  {
    const glm::vec3& a = verts[i];
    const glm::vec3& b = verts[(i + 1) % count];
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
  }
  return n;
}
} // namespace
