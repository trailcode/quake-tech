#include "csg_clip2d.h"

#include <algorithm>
#include <cmath>

namespace
{
qt::Plane plane_xy_(const glm::vec2& point, const glm::vec2& inward);
bool      clip_inside_plane_(const qt::Plane& plane, Csg_seg2& seg);
} // namespace

std::vector<qt::Plane> csg_square2d_planes(const glm::vec2& min, const glm::vec2& max)
{
  std::vector<qt::Plane> planes;
  planes.push_back(plane_xy_(glm::vec2(min.x, min.y), glm::vec2(1.0f, 0.0f)));
  planes.push_back(plane_xy_(glm::vec2(max.x, min.y), glm::vec2(-1.0f, 0.0f)));
  planes.push_back(plane_xy_(glm::vec2(min.x, min.y), glm::vec2(0.0f, 1.0f)));
  planes.push_back(plane_xy_(glm::vec2(min.x, max.y), glm::vec2(0.0f, -1.0f)));
  return planes;
}

bool csg_point_in_brush2d(const std::vector<qt::Plane>& inward, const glm::vec2& p)
{
  const glm::vec3 q(p.x, p.y, 0.0f);
  for (const qt::Plane& plane : inward)
  {
    if (plane.signed_distance(q) < -qt::c_plane_epsilon)
      return false;
  }
  return true;
}

std::vector<Csg_seg2> csg_clip_segment_inside(const std::vector<qt::Plane>& inward, const Csg_seg2& seg)
{
  Csg_seg2 cur = seg;
  for (const qt::Plane& plane : inward)
  {
    if (!clip_inside_plane_(plane, cur))
      return {};
  }
  if (csg_seg2_length(cur) <= qt::c_plane_epsilon)
    return {};
  else
    return {cur};
}

std::vector<Csg_seg2> csg_clip_segment_outside(const std::vector<qt::Plane>& inward, const Csg_seg2& seg)
{
  const std::vector<Csg_seg2> inside = csg_clip_segment_inside(inward, seg);
  if (inside.empty())
    return {seg};
  else
  {
    std::vector<Csg_seg2> out;
    const glm::vec2       d    = seg.b - seg.a;
    const float           len2 = glm::dot(d, d);
    if (len2 <= qt::c_plane_epsilon * qt::c_plane_epsilon)
      return out;

    auto t_of = [&](const glm::vec2& p)
    {
      return glm::dot(p - seg.a, d) / len2;
    };

    float t0 = t_of(inside[0].a);
    float t1 = t_of(inside[0].b);
    if (t0 > t1)
      std::swap(t0, t1);
    t0 = std::clamp(t0, 0.0f, 1.0f);
    t1 = std::clamp(t1, 0.0f, 1.0f);
    if (t0 > qt::c_plane_epsilon)
      out.push_back({seg.a, seg.a + d * t0});

    if (t1 < 1.0f - qt::c_plane_epsilon)
      out.push_back({seg.a + d * t1, seg.b});
    return out;
  }
}

float csg_seg2_length(const Csg_seg2& seg) { return glm::length(seg.b - seg.a); }

namespace
{
qt::Plane plane_xy_(const glm::vec2& point, const glm::vec2& inward)
{
  return qt::plane_from_point_normal(glm::vec3(point.x, point.y, 0.0f), glm::vec3(inward.x, inward.y, 0.0f));
}

bool clip_inside_plane_(const qt::Plane& plane, Csg_seg2& seg)
{
  const glm::vec3 a(seg.a.x, seg.a.y, 0.0f);
  const glm::vec3 b(seg.b.x, seg.b.y, 0.0f);
  const float     da   = plane.signed_distance(a);
  const float     db   = plane.signed_distance(b);
  const bool      a_in = da >= -qt::c_plane_epsilon;
  const bool      b_in = db >= -qt::c_plane_epsilon;
  if (!a_in && !b_in)
    return false;
  else if (a_in && b_in)
    return true;
  else
  {
    const float     t   = da / (da - db);
    const glm::vec2 hit = seg.a + (seg.b - seg.a) * t;
    if (!a_in)
      seg.a = hit;
    else
      seg.b = hit;
    return csg_seg2_length(seg) > qt::c_plane_epsilon;
  }
}
} // namespace
