#include <cull/frustum.h> // lesson 11
#include <geom/aabb.h> // lesson 03

#include <cmath>

namespace qt
{

namespace
{
// Row `r` of a column-major GLM matrix as (a, b, c, d) for a*x + b*y + c*z + d.
glm::vec4 row_(const glm::mat4& m, int r)
{
  return glm::vec4(m[0][r], m[1][r], m[2][r], m[3][r]);
}

// Clip plane (a,b,c,d) with a*x+b*y+c*z+d >= 0 inside, as a unit-normal Plane (front = inside).
Plane from_clip_(const glm::vec4& c)
{
  const glm::vec3 n(c.x, c.y, c.z);
  const float     len = glm::length(n);
  if (len < 1e-12f)
    return Plane{};

  Plane plane;
  plane.normal   = n / len;
  plane.distance = -c.w / len;
  return plane;
}

glm::vec3 positive_vertex_(const Aabb& box, const glm::vec3& normal)
{
  return glm::vec3(normal.x >= 0.0f ? box.hi.x : box.lo.x, normal.y >= 0.0f ? box.hi.y : box.lo.y,
                   normal.z >= 0.0f ? box.hi.z : box.lo.z);
}
} // namespace

std::array<Plane, c_frustum_plane_count> frustum_planes(const glm::mat4& view_proj)
{
  const glm::vec4 r0 = row_(view_proj, 0);
  const glm::vec4 r1 = row_(view_proj, 1);
  const glm::vec4 r2 = row_(view_proj, 2);
  const glm::vec4 r3 = row_(view_proj, 3);

  std::array<Plane, c_frustum_plane_count> out{};
  out[static_cast<size_t>(Frustum_plane::Left)]   = from_clip_(r3 + r0);
  out[static_cast<size_t>(Frustum_plane::Right)]  = from_clip_(r3 - r0);
  out[static_cast<size_t>(Frustum_plane::Bottom)] = from_clip_(r3 + r1);
  out[static_cast<size_t>(Frustum_plane::Top)]    = from_clip_(r3 - r1);
  // WebGPU / ZO: clip z is 0..w, so the near plane is row 2, not OpenGL's row3+row2.
  out[static_cast<size_t>(Frustum_plane::Near)] = from_clip_(r2);
  out[static_cast<size_t>(Frustum_plane::Far)]  = from_clip_(r3 - r2);
  return out;
}

bool aabb_behind_plane(const Aabb& box, const Plane& plane)
{
  const glm::vec3 p = positive_vertex_(box, plane.normal);
  return plane.signed_distance(p) < -c_plane_epsilon;
}

bool aabb_in_frustum(const Aabb& box, const std::array<Plane, c_frustum_plane_count>& planes)
{
  Aabb clipped = box;
  if (clipped.hi.x < clipped.lo.x || clipped.hi.y < clipped.lo.y || clipped.hi.z < clipped.lo.z)
    clipped.hi = clipped.lo;

  for (const Plane& plane : planes)
  {
    if (aabb_behind_plane(clipped, plane))
      return false;
  }
  return true;
}

bool polygon_in_frustum(const Convex_polygon& polygon, const std::array<Plane, c_frustum_plane_count>& planes)
{
  if (polygon.vertices.size() < 3)
    return false;

  Convex_polygon poly = polygon;
  for (size_t i = 0; i < planes.size(); ++i)
  {
    if (!(i != static_cast<size_t>(Frustum_plane::Near)))
      continue;

    const Plane&        plane = planes[i];
    const Polygon_class cls   = classify_polygon(plane, poly);
    if (cls == Polygon_class::Back)
      return false;
    else if (cls == Polygon_class::Spanning)
    {
      const Polygon_split split = split_polygon(plane, poly);
      if (split.front.vertices.size() < 3)
        return false;
      else
        poly = split.front;
    }
  }
  return poly.vertices.size() >= 3;
}

} // namespace qt
