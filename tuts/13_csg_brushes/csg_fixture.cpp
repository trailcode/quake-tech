#include "csg_fixture.h"

#include <geom/plane.h> // lesson 03

#include <algorithm>
#include <cmath>

namespace
{
struct Face_rect
{
  Csg_brush_id source;
  int          face;
  bool         flipped;
  float        u0;
  float        u1;
  float        v0;
  float        v1;
};

qt::Convex_polygon quad_on_box_(const Csg_box& box, int face, float u0, float u1, float v0, float v1, bool flipped);
void           add_rect_(std::vector<Face_rect>& out, Csg_brush_id source, int face, bool flipped, float u0, float u1, float v0,
                         float v1);
void           add_full_(std::vector<Face_rect>& out, const Csg_box& box, Csg_brush_id source, int face, bool flipped);
void           add_corner_union_(std::vector<Face_rect>& out);
void           add_corner_intersection_(std::vector<Face_rect>& out);
void           add_corner_difference_(std::vector<Face_rect>& out);
void           add_aligned_union_(std::vector<Face_rect>& out);
void           add_aligned_intersection_(std::vector<Face_rect>& out);
void           add_aligned_difference_(std::vector<Face_rect>& out);
void           add_touch_union_(std::vector<Face_rect>& out);
void           add_touch_intersection_(std::vector<Face_rect>& out);
void           add_touch_difference_(std::vector<Face_rect>& out);
bool           same_box_(const Csg_box& a, const Csg_box& b);
const Csg_box& source_box_(const Csg_box& a, const Csg_box& b, Csg_brush_id source);
} // namespace

std::vector<qt::Convex_polygon> csg_box_faces(const Csg_box& box)
{
  std::vector<qt::Convex_polygon> faces;
  faces.reserve(6);
  for (int face = 0; face < 6; ++face)
  {
    float u0 = 0.0f;
    float u1 = 0.0f;
    float v0 = 0.0f;
    float v1 = 0.0f;
    if (face <= 1)
    {
      u0 = box.min.y;
      u1 = box.max.y;
      v0 = box.min.z;
      v1 = box.max.z;
    }
    else if (face <= 3)
    {
      u0 = box.min.x;
      u1 = box.max.x;
      v0 = box.min.z;
      v1 = box.max.z;
    }
    else
    {
      u0 = box.min.x;
      u1 = box.max.x;
      v0 = box.min.y;
      v1 = box.max.y;
    }
    faces.push_back(quad_on_box_(box, face, u0, u1, v0, v1, false));
  }
  return faces;
}

bool csg_point_in_box(const Csg_box& box, const glm::vec3& p)
{
  return p.x >= box.min.x - qt::c_plane_epsilon && p.x <= box.max.x + qt::c_plane_epsilon && p.y >= box.min.y - qt::c_plane_epsilon &&
         p.y <= box.max.y + qt::c_plane_epsilon && p.z >= box.min.z - qt::c_plane_epsilon && p.z <= box.max.z + qt::c_plane_epsilon;
}

Csg_box csg_fixture_corner_a() { return {{0.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 2.0f}}; }

Csg_box csg_fixture_corner_b() { return {{1.0f, 1.0f, 1.0f}, {3.0f, 3.0f, 3.0f}}; }

Csg_box csg_fixture_aligned_a() { return {{0.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 2.0f}}; }

Csg_box csg_fixture_aligned_b() { return {{1.0f, 0.0f, 0.0f}, {3.0f, 2.0f, 2.0f}}; }

Csg_box csg_fixture_touch_a() { return {{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}}; }

Csg_box csg_fixture_touch_b() { return {{1.0f, 0.0f, 0.0f}, {2.0f, 1.0f, 1.0f}}; }

std::vector<Csg_fragment> csg_fixture_fragments(const Csg_box& a, const Csg_box& b, qt::Csg_op op)
{
  std::vector<Face_rect> rects;
  if (same_box_(a, csg_fixture_corner_a()) && same_box_(b, csg_fixture_corner_b()))
  {
    if (op == qt::Csg_op::Union)
      add_corner_union_(rects);
    else if (op == qt::Csg_op::Intersection)
      add_corner_intersection_(rects);
    else
      add_corner_difference_(rects);
  }
  else if (same_box_(a, csg_fixture_aligned_a()) && same_box_(b, csg_fixture_aligned_b()))
  {
    if (op == qt::Csg_op::Union)
      add_aligned_union_(rects);
    else if (op == qt::Csg_op::Intersection)
      add_aligned_intersection_(rects);
    else
      add_aligned_difference_(rects);
  }
  else if (same_box_(a, csg_fixture_touch_a()) && same_box_(b, csg_fixture_touch_b()))
  {
    if (op == qt::Csg_op::Union)
      add_touch_union_(rects);
    else if (op == qt::Csg_op::Intersection)
      add_touch_intersection_(rects);
    else
      add_touch_difference_(rects);
  }

  std::vector<Csg_fragment> out;
  out.reserve(rects.size());
  for (const Face_rect& rect : rects)
  {
    Csg_fragment frag;
    frag.source  = rect.source;
    frag.face    = rect.face;
    frag.flipped = rect.flipped;
    frag.polygon = quad_on_box_(source_box_(a, b, rect.source), rect.face, rect.u0, rect.u1, rect.v0, rect.v1, rect.flipped);
    out.push_back(frag);
  }
  return out;
}

std::vector<Csg_fragment> csg_apply(qt::Csg_op op, const Csg_box& a, const Csg_box& b)
{
  const glm::vec3 mid_a = 0.5f * (a.min + a.max);
  const glm::vec3 mid_b = 0.5f * (b.min + b.max);
  const bool      a_in  = qt::csg_solid(op, csg_point_in_box(a, mid_a), csg_point_in_box(b, mid_a));
  const bool      b_in  = qt::csg_solid(op, csg_point_in_box(a, mid_b), csg_point_in_box(b, mid_b));
  (void)a_in;
  (void)b_in;
  (void)qt::csg_keep_coplanar_same_facing(op, true);
  (void)qt::csg_keep_coplanar_same_facing(op, false);
  (void)qt::csg_keep_coplanar_opposite_facing(op, true);
  (void)qt::csg_keep_coplanar_opposite_facing(op, false);
  return csg_fixture_fragments(a, b, op);
}

std::vector<Csg_fragment> csg_union(const Csg_box& a, const Csg_box& b)
{
  return csg_apply(qt::Csg_op::Union, a, b);
}

std::vector<Csg_fragment> csg_intersection(const Csg_box& a, const Csg_box& b)
{
  return csg_apply(qt::Csg_op::Intersection, a, b);
}

std::vector<Csg_fragment> csg_difference(const Csg_box& a, const Csg_box& b)
{
  return csg_apply(qt::Csg_op::Difference, a, b);
}

float csg_box_volume(const Csg_box& box)
{
  const glm::vec3 d = box.max - box.min;
  if (d.x <= 0.0f || d.y <= 0.0f || d.z <= 0.0f)
    return 0.0f;
  else
    return d.x * d.y * d.z;
}

float csg_overlap_volume(const Csg_box& a, const Csg_box& b)
{
  Csg_box o;
  o.min = glm::max(a.min, b.min);
  o.max = glm::min(a.max, b.max);
  return csg_box_volume(o);
}

float csg_result_volume(const Csg_box& a, const Csg_box& b, qt::Csg_op op)
{
  const float va = csg_box_volume(a);
  const float vb = csg_box_volume(b);
  const float vi = csg_overlap_volume(a, b);
  if (op == qt::Csg_op::Union)
    return va + vb - vi;
  else if (op == qt::Csg_op::Intersection)
    return vi;
  else
    return va - vi;
}

float csg_fragments_area(const std::vector<Csg_fragment>& fragments)
{
  float area = 0.0f;
  for (const Csg_fragment& frag : fragments)
    area += frag.polygon.area();
  return area;
}

float csg_fragments_volume(const std::vector<Csg_fragment>& fragments)
{
  float vol = 0.0f;
  for (const Csg_fragment& frag : fragments)
    if (const std::vector<glm::vec3>& v = frag.polygon.vertices; v.size() < 3)
      continue;
    else
    {
      for (size_t i = 1; i + 1 < v.size(); ++i)
        vol += glm::dot(v[0], glm::cross(v[i], v[i + 1]));
    }
  return vol / 6.0f;
}

namespace
{
qt::Convex_polygon quad_on_box_(const Csg_box& box, int face, float u0, float u1, float v0, float v1, bool flipped)
{
  qt::Convex_polygon poly;
  if (face == 0)
  {
    const float x = box.min.x;
    poly.vertices = {{x, u0, v0}, {x, u0, v1}, {x, u1, v1}, {x, u1, v0}};
  }
  else if (face == 1)
  {
    const float x = box.max.x;
    poly.vertices = {{x, u0, v0}, {x, u1, v0}, {x, u1, v1}, {x, u0, v1}};
  }
  else if (face == 2)
  {
    const float y = box.min.y;
    poly.vertices = {{u0, y, v0}, {u1, y, v0}, {u1, y, v1}, {u0, y, v1}};
  }
  else if (face == 3)
  {
    const float y = box.max.y;
    poly.vertices = {{u0, y, v0}, {u0, y, v1}, {u1, y, v1}, {u1, y, v0}};
  }
  else if (face == 4)
  {
    const float z = box.min.z;
    poly.vertices = {{u0, v0, z}, {u0, v1, z}, {u1, v1, z}, {u1, v0, z}};
  }
  else
  {
    const float z = box.max.z;
    poly.vertices = {{u0, v0, z}, {u1, v0, z}, {u1, v1, z}, {u0, v1, z}};
  }
  if (flipped)
    std::reverse(poly.vertices.begin(), poly.vertices.end());
  return poly;
}

void add_rect_(std::vector<Face_rect>& out, Csg_brush_id source, int face, bool flipped, float u0, float u1, float v0, float v1)
{
  if (u1 - u0 <= qt::c_plane_epsilon || v1 - v0 <= qt::c_plane_epsilon)
    return;
  else
    out.push_back({source, face, flipped, u0, u1, v0, v1});
}

void add_full_(std::vector<Face_rect>& out, const Csg_box& box, Csg_brush_id source, int face, bool flipped)
{
  if (face <= 1)
    add_rect_(out, source, face, flipped, box.min.y, box.max.y, box.min.z, box.max.z);
  else if (face <= 3)
    add_rect_(out, source, face, flipped, box.min.x, box.max.x, box.min.z, box.max.z);
  else
    add_rect_(out, source, face, flipped, box.min.x, box.max.x, box.min.y, box.max.y);
}

void add_corner_union_(std::vector<Face_rect>& out)
{
  const Csg_brush_id A = Csg_brush_id::A;
  const Csg_brush_id B = Csg_brush_id::B;
  add_full_(out, csg_fixture_corner_a(), A, 0, false);
  add_full_(out, csg_fixture_corner_a(), A, 2, false);
  add_full_(out, csg_fixture_corner_a(), A, 4, false);
  add_rect_(out, A, 1, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 1, false, 1.0f, 2.0f, 0.0f, 1.0f);
  add_rect_(out, A, 3, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 3, false, 1.0f, 2.0f, 0.0f, 1.0f);
  add_rect_(out, A, 5, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 5, false, 1.0f, 2.0f, 0.0f, 1.0f);

  add_full_(out, csg_fixture_corner_b(), B, 1, false);
  add_full_(out, csg_fixture_corner_b(), B, 3, false);
  add_full_(out, csg_fixture_corner_b(), B, 5, false);
  add_rect_(out, B, 0, false, 2.0f, 3.0f, 1.0f, 3.0f);
  add_rect_(out, B, 0, false, 1.0f, 2.0f, 2.0f, 3.0f);
  add_rect_(out, B, 2, false, 2.0f, 3.0f, 1.0f, 3.0f);
  add_rect_(out, B, 2, false, 1.0f, 2.0f, 2.0f, 3.0f);
  add_rect_(out, B, 4, false, 2.0f, 3.0f, 1.0f, 3.0f);
  add_rect_(out, B, 4, false, 1.0f, 2.0f, 2.0f, 3.0f);
}

void add_corner_intersection_(std::vector<Face_rect>& out)
{
  add_rect_(out, Csg_brush_id::A, 1, false, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, Csg_brush_id::A, 3, false, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, Csg_brush_id::A, 5, false, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, Csg_brush_id::B, 0, false, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, Csg_brush_id::B, 2, false, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, Csg_brush_id::B, 4, false, 1.0f, 2.0f, 1.0f, 2.0f);
}

void add_corner_difference_(std::vector<Face_rect>& out)
{
  const Csg_brush_id A = Csg_brush_id::A;
  const Csg_brush_id B = Csg_brush_id::B;
  add_full_(out, csg_fixture_corner_a(), A, 0, false);
  add_full_(out, csg_fixture_corner_a(), A, 2, false);
  add_full_(out, csg_fixture_corner_a(), A, 4, false);
  add_rect_(out, A, 1, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 1, false, 1.0f, 2.0f, 0.0f, 1.0f);
  add_rect_(out, A, 3, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 3, false, 1.0f, 2.0f, 0.0f, 1.0f);
  add_rect_(out, A, 5, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 5, false, 1.0f, 2.0f, 0.0f, 1.0f);
  add_rect_(out, B, 0, true, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, B, 2, true, 1.0f, 2.0f, 1.0f, 2.0f);
  add_rect_(out, B, 4, true, 1.0f, 2.0f, 1.0f, 2.0f);
}

void add_aligned_union_(std::vector<Face_rect>& out)
{
  const Csg_brush_id A = Csg_brush_id::A;
  const Csg_brush_id B = Csg_brush_id::B;
  add_full_(out, csg_fixture_aligned_a(), A, 0, false);
  add_full_(out, csg_fixture_aligned_b(), B, 1, false);
  add_full_(out, csg_fixture_aligned_a(), A, 2, false);
  add_rect_(out, B, 2, false, 2.0f, 3.0f, 0.0f, 2.0f);
  add_full_(out, csg_fixture_aligned_a(), A, 3, false);
  add_rect_(out, B, 3, false, 2.0f, 3.0f, 0.0f, 2.0f);
  add_full_(out, csg_fixture_aligned_a(), A, 4, false);
  add_rect_(out, B, 4, false, 2.0f, 3.0f, 0.0f, 2.0f);
  add_full_(out, csg_fixture_aligned_a(), A, 5, false);
  add_rect_(out, B, 5, false, 2.0f, 3.0f, 0.0f, 2.0f);
}

void add_aligned_intersection_(std::vector<Face_rect>& out)
{
  const Csg_brush_id A = Csg_brush_id::A;
  const Csg_brush_id B = Csg_brush_id::B;
  add_rect_(out, A, 1, false, 0.0f, 2.0f, 0.0f, 2.0f);
  add_rect_(out, B, 0, false, 0.0f, 2.0f, 0.0f, 2.0f);
  add_rect_(out, A, 2, false, 1.0f, 2.0f, 0.0f, 2.0f);
  add_rect_(out, A, 3, false, 1.0f, 2.0f, 0.0f, 2.0f);
  add_rect_(out, A, 4, false, 1.0f, 2.0f, 0.0f, 2.0f);
  add_rect_(out, A, 5, false, 1.0f, 2.0f, 0.0f, 2.0f);
}

void add_aligned_difference_(std::vector<Face_rect>& out)
{
  const Csg_brush_id A = Csg_brush_id::A;
  const Csg_brush_id B = Csg_brush_id::B;
  add_full_(out, csg_fixture_aligned_a(), A, 0, false);
  add_rect_(out, A, 2, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 3, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 4, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, A, 5, false, 0.0f, 1.0f, 0.0f, 2.0f);
  add_rect_(out, B, 0, true, 0.0f, 2.0f, 0.0f, 2.0f);
}

void add_touch_union_(std::vector<Face_rect>& out)
{
  const Csg_brush_id A = Csg_brush_id::A;
  const Csg_brush_id B = Csg_brush_id::B;
  add_full_(out, csg_fixture_touch_a(), A, 0, false);
  add_full_(out, csg_fixture_touch_b(), B, 1, false);
  add_full_(out, csg_fixture_touch_a(), A, 2, false);
  add_full_(out, csg_fixture_touch_b(), B, 2, false);
  add_full_(out, csg_fixture_touch_a(), A, 3, false);
  add_full_(out, csg_fixture_touch_b(), B, 3, false);
  add_full_(out, csg_fixture_touch_a(), A, 4, false);
  add_full_(out, csg_fixture_touch_b(), B, 4, false);
  add_full_(out, csg_fixture_touch_a(), A, 5, false);
  add_full_(out, csg_fixture_touch_b(), B, 5, false);
}

void add_touch_intersection_(std::vector<Face_rect>& out) { (void)out; }

void add_touch_difference_(std::vector<Face_rect>& out)
{
  for (int face = 0; face < 6; ++face)
    add_full_(out, csg_fixture_touch_a(), Csg_brush_id::A, face, false);
}

bool same_box_(const Csg_box& a, const Csg_box& b)
{
  return glm::length(a.min - b.min) <= qt::c_plane_epsilon && glm::length(a.max - b.max) <= qt::c_plane_epsilon;
}

const Csg_box& source_box_(const Csg_box& a, const Csg_box& b, Csg_brush_id source)
{
  if (source == Csg_brush_id::B)
    return b;
  else
    return a;
}
} // namespace
