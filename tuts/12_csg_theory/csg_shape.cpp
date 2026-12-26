#include "csg_shape.h"

#include "csg_fixture.h"
#include <geom/plane.h> // lesson 03

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
void add_tri_(std::vector<qt::Convex_polygon>& out, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
              const glm::vec3& color)
{
  qt::Convex_polygon poly;
  poly.vertices = {a, b, c};
  poly.color    = color;
  const glm::vec3 n = poly.normal();
  if (glm::length(n) < 1.0e-6f)
    return;
  else
    out.push_back(poly);
}

void add_fan_(std::vector<qt::Convex_polygon>& out, const glm::vec3& center, const std::vector<glm::vec3>& rim, bool flip,
              const glm::vec3& color)
{
  if (rim.size() < 3)
    return;
  else
  {
    for (size_t i = 0; i < rim.size(); ++i)
    {
      const glm::vec3& a = rim[i];
      const glm::vec3& b = rim[(i + 1) % rim.size()];
      if (flip)
        add_tri_(out, center, b, a, color);
      else
        add_tri_(out, center, a, b, color);
    }
  }
}

std::vector<qt::Convex_polygon> box_faces_(const glm::vec3& mn, const glm::vec3& mx)
{
  return csg_box_faces({mn, mx});
}

std::vector<glm::vec3> icosa_verts_()
{
  const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
  std::vector<glm::vec3> v = {
      {-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t},
      {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1},
  };

  for (glm::vec3& p : v)
    p = glm::normalize(p);
  return v;
}

void fix_outward_(std::vector<qt::Convex_polygon>& faces, const glm::vec3& solid_point)
{
  for (qt::Convex_polygon& poly : faces)
  {
    if (poly.vertices.size() < 3)
      continue;
    else
    {
      const glm::vec3 n   = poly.normal();
      const glm::vec3 mid = (poly.vertices[0] + poly.vertices[1] + poly.vertices[2]) / 3.0f;
      // Empty is in front of the face; the solid point must lie behind.
      if (glm::dot(n, solid_point - mid) > 0.0f)
        std::reverse(poly.vertices.begin(), poly.vertices.end());
    }
  }
}

void subdivide_sphere_(std::vector<glm::ivec3>& faces, std::vector<glm::vec3>& verts)
{
  std::vector<glm::ivec3> next;
  next.reserve(faces.size() * 4);
  for (const glm::ivec3& f : faces)
  {
    const glm::vec3 m01 = glm::normalize(0.5f * (verts[static_cast<size_t>(f.x)] + verts[static_cast<size_t>(f.y)]));
    const glm::vec3 m12 = glm::normalize(0.5f * (verts[static_cast<size_t>(f.y)] + verts[static_cast<size_t>(f.z)]));
    const glm::vec3 m20 = glm::normalize(0.5f * (verts[static_cast<size_t>(f.z)] + verts[static_cast<size_t>(f.x)]));
    const int       i01 = static_cast<int>(verts.size());
    verts.push_back(m01);
    const int i12 = static_cast<int>(verts.size());
    verts.push_back(m12);
    const int i20 = static_cast<int>(verts.size());
    verts.push_back(m20);
    next.push_back({f.x, i01, i20});
    next.push_back({f.y, i12, i01});
    next.push_back({f.z, i20, i12});
    next.push_back({i01, i12, i20});
  }
  faces.swap(next);
}

std::vector<qt::Convex_polygon> sphere_faces_(const glm::vec3& mn, const glm::vec3& mx)
{
  const glm::vec3 center = 0.5f * (mn + mx);
  const glm::vec3 ext    = mx - mn;
  const float     radius = 0.5f * std::min(ext.x, std::min(ext.y, ext.z));
  if (radius <= qt::c_plane_epsilon)
    return {};

  std::vector<glm::vec3> verts = icosa_verts_();
  std::vector<glm::ivec3> faces = {
      {0, 11, 5}, {0, 5, 1},  {0, 1, 7},  {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4},
      {11, 10, 2}, {10, 7, 6}, {7, 1, 8},  {3, 9, 4},  {3, 4, 2},  {3, 2, 6}, {3, 6, 8},
      {3, 8, 9},  {4, 9, 5},  {2, 4, 11}, {6, 2, 10}, {8, 6, 7},  {9, 8, 1},
  };

  for (int i = 0; i < c_csg_sphere_subdivs; ++i)
    subdivide_sphere_(faces, verts);

  const glm::vec3 color(0.55f, 0.55f, 0.60f);
  std::vector<qt::Convex_polygon> out;
  out.reserve(faces.size());
  for (const glm::ivec3& f : faces)
  {
    const glm::vec3 a = center + radius * verts[static_cast<size_t>(f.x)];
    const glm::vec3 b = center + radius * verts[static_cast<size_t>(f.y)];
    const glm::vec3 c = center + radius * verts[static_cast<size_t>(f.z)];
    add_tri_(out, a, b, c, color);
  }
  fix_outward_(out, center);
  return out;
}

std::vector<glm::vec3> ring_(const glm::vec3& center, float radius, float z, int segments)
{
  std::vector<glm::vec3> rim;
  rim.reserve(static_cast<size_t>(segments));
  for (int i = 0; i < segments; ++i)
  {
    const float a = (static_cast<float>(i) / static_cast<float>(segments)) * 6.2831853f;
    rim.push_back({center.x + radius * std::cos(a), center.y + radius * std::sin(a), z});
  }
  return rim;
}

std::vector<qt::Convex_polygon> cone_faces_(const glm::vec3& mn, const glm::vec3& mx)
{
  const glm::vec3 center = 0.5f * (mn + mx);
  const glm::vec3 ext    = mx - mn;
  const float     radius = 0.5f * std::min(ext.x, ext.y);
  if (radius <= qt::c_plane_epsilon || ext.z <= qt::c_plane_epsilon)
    return {};

  const glm::vec3 color(0.55f, 0.55f, 0.60f);
  const glm::vec3 apex(center.x, center.y, mx.z);
  const std::vector<glm::vec3> base = ring_({center.x, center.y, mn.z}, radius, mn.z, c_csg_shape_segments);

  std::vector<qt::Convex_polygon> out;
  out.reserve(static_cast<size_t>(c_csg_shape_segments) * 2u);
  // Base: normal -Z into empty below the cone.
  add_fan_(out, {center.x, center.y, mn.z}, base, true, color);
  for (size_t i = 0; i < base.size(); ++i)
  {
    const glm::vec3& a = base[i];
    const glm::vec3& b = base[(i + 1) % base.size()];
    add_tri_(out, a, b, apex, color);
  }
  fix_outward_(out, center);
  return out;
}

std::vector<qt::Convex_polygon> tetra_faces_(const glm::vec3& mn, const glm::vec3& mx)
{
  const glm::vec3 c   = 0.5f * (mn + mx);
  const glm::vec3 ext = mx - mn;
  const float     s   = 0.5f * std::min(ext.x, std::min(ext.y, ext.z));
  if (s <= qt::c_plane_epsilon)
    return {};

  // Regular tetrahedron, scaled so it sits inside the AABB.
  const float k = s * 0.9f;
  const glm::vec3 v0 = c + glm::vec3(1, 1, 1) * k;
  const glm::vec3 v1 = c + glm::vec3(1, -1, -1) * k;
  const glm::vec3 v2 = c + glm::vec3(-1, 1, -1) * k;
  const glm::vec3 v3 = c + glm::vec3(-1, -1, 1) * k;
  const glm::vec3 color(0.55f, 0.55f, 0.60f);

  std::vector<qt::Convex_polygon> out;
  out.reserve(4);
  // Winding so each normal points away from the centroid.
  add_tri_(out, v0, v1, v2, color);
  add_tri_(out, v0, v2, v3, color);
  add_tri_(out, v0, v3, v1, color);
  add_tri_(out, v1, v3, v2, color);
  fix_outward_(out, c);
  return out;
}

std::vector<qt::Convex_polygon> cylinder_faces_(const glm::vec3& mn, const glm::vec3& mx)
{
  const glm::vec3 center = 0.5f * (mn + mx);
  const glm::vec3 ext    = mx - mn;
  const float     radius = 0.5f * std::min(ext.x, ext.y);
  if (radius <= qt::c_plane_epsilon || ext.z <= qt::c_plane_epsilon)
    return {};

  const glm::vec3 color(0.55f, 0.55f, 0.60f);
  const std::vector<glm::vec3> bot = ring_({center.x, center.y, mn.z}, radius, mn.z, c_csg_shape_segments);
  const std::vector<glm::vec3> top = ring_({center.x, center.y, mx.z}, radius, mx.z, c_csg_shape_segments);

  std::vector<qt::Convex_polygon> out;
  out.reserve(static_cast<size_t>(c_csg_shape_segments) * 3u);
  add_fan_(out, {center.x, center.y, mn.z}, bot, true, color);
  add_fan_(out, {center.x, center.y, mx.z}, top, false, color);
  for (size_t i = 0; i < bot.size(); ++i)
  {
    const size_t j = (i + 1) % bot.size();
    add_tri_(out, bot[i], bot[j], top[j], color);
    add_tri_(out, bot[i], top[j], top[i], color);
  }
  fix_outward_(out, center);
  return out;
}
} // namespace

std::vector<qt::Convex_polygon> csg_shape_faces(Csg_shape shape, const qt::Aabb& bounds)
{
  const glm::vec3 bounds_min = bounds.lo;
  const glm::vec3 bounds_max = bounds.hi;
  const glm::vec3 d          = bounds.extent();
  if (d.x <= qt::c_plane_epsilon || d.y <= qt::c_plane_epsilon || d.z <= qt::c_plane_epsilon)
    return {};

  if (shape == Csg_shape::Sphere)
    return sphere_faces_(bounds_min, bounds_max);
  else if (shape == Csg_shape::Cone)
    return cone_faces_(bounds_min, bounds_max);
  else if (shape == Csg_shape::Tetrahedron)
    return tetra_faces_(bounds_min, bounds_max);
  else if (shape == Csg_shape::Cylinder)
    return cylinder_faces_(bounds_min, bounds_max);
  else
    return box_faces_(bounds_min, bounds_max);
}
