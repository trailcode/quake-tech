#include "render_overlay.h"

#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <map>
#include <utility>

namespace
{
// Smallest and largest outline width (meters) and the width per meter of distance (about 3 pixels on screen).
constexpr float c_outline_min_m     = 0.02f;
constexpr float c_outline_max_m     = 0.3f;
constexpr float c_outline_per_meter = 0.006f;
// Debug lines (frustum / camera AABB): about 1 pixel per face so a shared edge reads as ~2 pixels.
constexpr float c_hairline_min_m     = 0.001f;
constexpr float c_hairline_max_m     = 0.04f;
constexpr float c_hairline_per_meter = 0.002f;
// At a sharp corner the inset point runs far from the vertex; this floor on the divisor caps that.
constexpr float c_min_miter_divisor = 0.25f;
constexpr float c_min_edge_m        = 1e-6f;

bool                   clip_to_front_(const qt::Plane& plane, qt::Convex_polygon& polygon);
std::vector<glm::vec3> distinct_vertices_(const qt::Convex_polygon& polygon);
void                   append_mesh_(qt::Mesh& dst, const qt::Mesh& src);
qt::Convex_polygon         plane_quad_(const qt::Plane& plane, const qt::Aabb& box);
} // namespace

qt::Aabb polygon_bounds(const std::vector<qt::Convex_polygon>& polygons)
{
  assert(!polygons.empty() && !polygons[0].vertices.empty() && "polygon_bounds needs at least one vertex");
  qt::Aabb box;
  box.lo = polygons[0].vertices[0];
  box.hi = box.lo;
  for (const qt::Convex_polygon& polygon : polygons)
  {
    for (const glm::vec3& v : polygon.vertices)
    {
      box.lo = glm::min(box.lo, v);
      box.hi = glm::max(box.hi, v);
    }
  }
  return box;
}

std::vector<qt::Convex_polygon> overlay_lifted_polygons(const qt::Convex_polygon& polygon, const glm::vec3& unit_normal, float lift_m)
{
  std::vector<qt::Convex_polygon> out;
  if (lift_m == 0.0f)
    out.push_back(polygon);
  else
  {
    qt::Convex_polygon front = polygon;
    qt::Convex_polygon back  = polygon;
    for (glm::vec3& p : front.vertices)
      p += unit_normal * lift_m;
    for (glm::vec3& p : back.vertices)
      p -= unit_normal * lift_m;
    out.push_back(front);
    out.push_back(back);
  }
  return out;
}

qt::Mesh plane_overlay_mesh(const qt::Plane& plane, const qt::Aabb& box, const glm::vec3& color, float lift_m)
{
  // A basis (u, v) in the plane with u x v = normal, so the square below is counterclockwise seen from the front.
  const glm::vec3 n      = plane.normal;
  const glm::vec3 helper = std::fabs(n.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 u      = glm::normalize(glm::cross(helper, n));
  const glm::vec3 v      = glm::cross(n, u);

  // The square is centered on the box's center projected onto the plane. Projection never moves a point farther
  // from the center, so a half-size equal to the box diagonal covers the box.
  const glm::vec3 center = box.center();
  const glm::vec3 foot   = center - n * plane.signed_distance(center);
  const float     half   = glm::length(box.extent());
  qt::Convex_polygon  square;
  square.vertices = {foot - half * u - half * v, foot + half * u - half * v, foot + half * u + half * v,
                     foot - half * u + half * v};
  square.color    = color;

  // Clip to the box: each of its six faces is a half-space (the front side is inside).
  for (int axis = 0; axis < 3; ++axis)
  {
    glm::vec3 e(0.0f);
    e[axis] = 1.0f;
    if (!clip_to_front_(qt::Plane{e, box.lo[axis]}, square) || !clip_to_front_(qt::Plane{-e, -box.hi[axis]}, square))
      return qt::Mesh{};
  }
  if (square.vertices.size() < 3 || square.area() < 1e-6f)
    return qt::Mesh{};

  return qt::build_mesh(overlay_lifted_polygons(square, n, lift_m));
}

qt::Mesh face_overlay_mesh(const qt::Convex_polygon& polygon, float lift_m, const glm::vec3& color)
{
  const std::vector<glm::vec3> points = distinct_vertices_(polygon);
  if (points.size() < 3)
    return qt::Mesh{};

  qt::Convex_polygon lifted;
  lifted.color           = color;
  lifted.vertices        = points;
  const glm::vec3 normal = lifted.normal();
  for (glm::vec3& p : lifted.vertices)
    p += normal * lift_m;
  return qt::build_mesh({lifted});
}

qt::Mesh face_outline_mesh(const qt::Convex_polygon& polygon, float width_m, float lift_m, const glm::vec3& color)
{
  const std::vector<glm::vec3> p = distinct_vertices_(polygon);
  const size_t                 n = p.size();
  if (n < 3)
    return qt::Mesh{};

  qt::Convex_polygon shape;
  shape.vertices         = p;
  const glm::vec3 normal = shape.normal();

  // Cap the width: a quarter of the inradius (twice the area over the perimeter, exact for a triangle or a tangential
  // polygon, close for the rest).
  float perimeter = 0.0f;
  for (size_t i = 0; i < n; ++i)
    perimeter += glm::length(p[(i + 1) % n] - p[i]);
  const float width = std::min(width_m, 0.25f * 2.0f * shape.area() / perimeter);

  // inward[i] is the in-plane unit direction from edge i (p[i] to p[i+1]) into the polygon: the interior is on the
  // left of every edge because the vertices run counterclockwise seen from the front.
  std::vector<glm::vec3> inward(n);
  for (size_t i = 0; i < n; ++i)
    inward[i] = glm::normalize(glm::cross(normal, p[(i + 1) % n] - p[i]));

  // Vertices 0..n-1 are the polygon's own corners, n..2n-1 the matching inset corners. The inset corner sits where
  // the two neighbouring edges' offset lines meet (a miter), so the band has an even width around the corner.
  qt::Mesh mesh;
  mesh.vertices.resize(2 * n);
  for (size_t i = 0; i < n; ++i)
  {
    const glm::vec3& before = inward[(i + n - 1) % n];
    const glm::vec3& after  = inward[i];
    const glm::vec3  miter  = width * (before + after) / std::max(1.0f + glm::dot(before, after), c_min_miter_divisor);
    const glm::vec3  outer  = p[i] + normal * lift_m;
    mesh.vertices[i]        = qt::Vertex{outer, color, normal};
    mesh.vertices[n + i]    = qt::Vertex{outer + miter, color, normal};
  }

  // One quad per edge, two triangles, counterclockwise seen from the front.
  for (size_t i = 0; i < n; ++i)
  {
    const uint32_t a = static_cast<uint32_t>(i);
    const uint32_t b = static_cast<uint32_t>((i + 1) % n);
    const uint32_t c = static_cast<uint32_t>(n + (i + 1) % n);
    const uint32_t d = static_cast<uint32_t>(n + i);
    mesh.triangle_indices.insert(mesh.triangle_indices.end(), {a, b, c, a, c, d});
  }
  return mesh;
}


namespace
{
glm::ivec3 quant_vertex_(const glm::vec3& v)
{
  return glm::ivec3(static_cast<int>(std::lround(v.x * 1.0e4f)), static_cast<int>(std::lround(v.y * 1.0e4f)),
                    static_cast<int>(std::lround(v.z * 1.0e4f)));
}

using Edge_key = std::pair<glm::ivec3, glm::ivec3>;

bool ivec3_less_(const glm::ivec3& a, const glm::ivec3& b)
{
  if (a.x != b.x)
    return a.x < b.x;

  if (a.y != b.y)
    return a.y < b.y;

  return a.z < b.z;
}

struct Edge_key_less_
{
  bool operator()(const Edge_key& u, const Edge_key& v) const
  {
    if (ivec3_less_(u.first, v.first))
      return true;

    if (ivec3_less_(v.first, u.first))
      return false;

    return ivec3_less_(u.second, v.second);
  }
};

Edge_key edge_key_(const glm::vec3& a, const glm::vec3& b)
{
  const glm::ivec3 qa = quant_vertex_(a);
  const glm::ivec3 qb = quant_vertex_(b);
  if (qa.x < qb.x || (qa.x == qb.x && (qa.y < qb.y || (qa.y == qb.y && qa.z < qb.z))))
    return {qa, qb};

  return {qb, qa};
}

struct Boundary_edge
{
  glm::vec3 a;
  glm::vec3 b;
  glm::vec3 inward;
  glm::vec3 normal;
};
} // namespace


qt::Mesh portal_wire_mesh(const qt::Convex_polygon& polygon, float lift_m, const glm::vec3& color)
{
  const std::vector<glm::vec3> p = distinct_vertices_(polygon);
  const size_t                 n = p.size();
  if (n < 3)
    return qt::Mesh{};

  qt::Convex_polygon shape;
  shape.vertices         = p;
  const glm::vec3 offset = shape.normal() * lift_m;

  qt::Mesh mesh;
  mesh.vertices.reserve(n * 4);
  mesh.triangle_indices.reserve(n * 6);
  for (size_t i = 0; i < n; ++i)
  {
    const glm::vec3 a = p[i] + offset;
    const glm::vec3 b = p[(i + 1) % n] + offset;
    if (glm::length(b - a) < c_min_edge_m)
      continue;

    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(qt::Vertex{a, color, b});
    mesh.vertices.push_back(qt::Vertex{a, color, b});
    mesh.vertices.push_back(qt::Vertex{b, color, a});
    mesh.vertices.push_back(qt::Vertex{b, color, a});
    mesh.triangle_indices.insert(mesh.triangle_indices.end(), {base, base + 1, base + 2, base + 1, base + 3, base + 2});
  }
  return mesh;
}

qt::Mesh region_outline_mesh(const std::vector<qt::Convex_polygon>& polygons, float width_m, float lift_m, const glm::vec3& color)
{
  if (polygons.empty() || width_m <= 0.0f)
    return qt::Mesh{};

  std::map<Edge_key, int, Edge_key_less_> counts;
  std::vector<Boundary_edge>              directed;
  directed.reserve(polygons.size() * 4);

  for (const qt::Convex_polygon& polygon : polygons)
  {
    const std::vector<glm::vec3> p = distinct_vertices_(polygon);
    if (p.size() < 3)
      continue;

    qt::Convex_polygon shape;
    shape.vertices         = p;
    const glm::vec3 normal = shape.normal();
    for (size_t i = 0; i < p.size(); ++i)
    {
      const glm::vec3 a      = p[i];
      const glm::vec3 b      = p[(i + 1) % p.size()];
      counts[edge_key_(a, b)] += 1;
      const glm::vec3 inward = glm::normalize(glm::cross(normal, b - a));
      directed.push_back({a, b, inward, normal});
    }
  }

  qt::Mesh mesh;
  for (const Boundary_edge& edge : directed)
  {
    if (counts[edge_key_(edge.a, edge.b)] != 1)
      continue;

    const glm::vec3 outer_a = edge.a + edge.normal * lift_m;
    const glm::vec3 outer_b = edge.b + edge.normal * lift_m;
    const glm::vec3 inner_a = outer_a + edge.inward * width_m;
    const glm::vec3 inner_b = outer_b + edge.inward * width_m;
    const uint32_t  base    = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(qt::Vertex{outer_a, color, edge.normal});
    mesh.vertices.push_back(qt::Vertex{outer_b, color, edge.normal});
    mesh.vertices.push_back(qt::Vertex{inner_b, color, edge.normal});
    mesh.vertices.push_back(qt::Vertex{inner_a, color, edge.normal});
    mesh.triangle_indices.insert(mesh.triangle_indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
  }
  return mesh;
}

float outline_width_m(float distance_m)
{
  return std::clamp(distance_m * c_outline_per_meter, c_outline_min_m, c_outline_max_m);
}

float hairline_width_m(float distance_m, float pixels)
{
  if (pixels <= 0.0f)
    return 0.0f;
  else
    return std::clamp(distance_m * c_hairline_per_meter * pixels, c_hairline_min_m * pixels, c_hairline_max_m * pixels);
}

namespace
{
// Keep the part of `polygon` on the front side of `plane`. Returns false when nothing is left.
bool clip_to_front_(const qt::Plane& plane, qt::Convex_polygon& polygon)
{
  const qt::Polygon_class where = qt::classify_polygon(plane, polygon);
  if (where == qt::Polygon_class::Back)
    return false;

  if (where == qt::Polygon_class::Spanning)
    polygon = qt::split_polygon(plane, polygon).front;
  return true;
}

void append_mesh_(qt::Mesh& dst, const qt::Mesh& src)
{
  const uint32_t base = static_cast<uint32_t>(dst.vertices.size());
  dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
  for (uint32_t index : src.triangle_indices)
    dst.triangle_indices.push_back(base + index);
  for (uint32_t index : src.edge_indices)
    dst.edge_indices.push_back(base + index);
}

// Large quad on `plane` centered on the box, big enough to cover it before clipping.
qt::Convex_polygon plane_quad_(const qt::Plane& plane, const qt::Aabb& box)
{
  const glm::vec3 n      = plane.normal;
  const glm::vec3 helper = std::fabs(n.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 u      = glm::normalize(glm::cross(helper, n));
  const glm::vec3 v      = glm::cross(n, u);
  const glm::vec3 center = box.center();
  const glm::vec3 foot   = center - n * plane.signed_distance(center);
  const float     half   = glm::length(box.extent());
  qt::Convex_polygon  square;
  square.vertices = {foot - half * u - half * v, foot + half * u - half * v, foot + half * u + half * v,
                     foot - half * u + half * v};
  return square;
}
} // namespace

qt::Mesh solid_cell_overlay_mesh(const qt::Bsp_tree& tree, const std::vector<qt::Bsp_path_step>& path, const qt::Aabb& box,
                             const glm::vec3& color, float lift_m)
{
  if (path.empty())
    return qt::Mesh{};

  // Region = front of each keep-plane. Back steps flip the node plane; the AABB adds six inward faces.
  std::vector<qt::Plane> keep;
  keep.reserve(path.size() + 6);
  for (const qt::Bsp_path_step& step : path)
  {
    const qt::Bsp_node& node  = tree.nodes[static_cast<size_t>(step.node)];
    const qt::Plane&    plane = tree.planes[static_cast<size_t>(node.plane)];
    keep.push_back(step.went_back ? qt::flip_plane(plane) : plane);
  }
  for (int axis = 0; axis < 3; ++axis)
  {
    glm::vec3 e(0.0f);
    e[axis] = 1.0f;
    keep.push_back(qt::Plane{e, box.lo[axis]});
    keep.push_back(qt::Plane{-e, -box.hi[axis]});
  }

  qt::Mesh out;
  for (size_t i = 0; i < keep.size(); ++i)
  {
    qt::Convex_polygon face = plane_quad_(keep[i], box);
    face.color          = color;
    bool ok             = true;
    for (size_t j = 0; j < keep.size() && ok; ++j)
    {
      if (j == i)
        continue;

      ok = clip_to_front_(keep[j], face);
    }
    if (!ok || face.vertices.size() < 3 || face.area() < 1e-6f)
      continue;

    // Clip can flip winding; the face must agree with the keep-plane normal.
    if (glm::dot(face.normal(), keep[i].normal) < 0.0f)
      std::reverse(face.vertices.begin(), face.vertices.end());
    append_mesh_(out, face_overlay_mesh(face, lift_m, color));
  }
  return out;
}

qt::Mesh aabb_overlay_mesh(const qt::Aabb& box, const glm::vec3& color)
{
  const glm::vec3 half = box.half_extent();
  if (half.x <= 0.0f || half.y <= 0.0f || half.z <= 0.0f)
    return qt::Mesh{};

  const glm::vec3 lo = box.lo;
  const glm::vec3 hi = box.hi;
  const float     dx = hi.x - lo.x;
  const float     dy = hi.y - lo.y;
  const float     dz = hi.z - lo.z;

  qt::Mesh out;
  auto add_face = [&](const glm::vec3& p0, const glm::vec3& a, const glm::vec3& b)
  {
    qt::Convex_polygon face;
    face.color    = color;
    face.vertices = {p0, p0 + a, p0 + a + b, p0 + b};
    append_mesh_(out, qt::build_mesh({face}));
  };

  // Winding: cross(a, b) points out of the box (into empty).
  add_face({lo.x, lo.y, lo.z}, {dx, 0, 0}, {0, dy, 0}); // -Z
  add_face({lo.x, lo.y, hi.z}, {0, dy, 0}, {dx, 0, 0}); // +Z
  add_face({lo.x, lo.y, lo.z}, {0, 0, dz}, {dx, 0, 0}); // -Y
  add_face({lo.x, hi.y, lo.z}, {dx, 0, 0}, {0, 0, dz}); // +Y
  add_face({lo.x, lo.y, lo.z}, {0, dy, 0}, {0, 0, dz}); // -X
  add_face({hi.x, lo.y, lo.z}, {0, 0, dz}, {0, dy, 0}); // +X
  return out;
}

qt::Mesh aabb_outline_mesh(const qt::Aabb& box, const glm::vec3& color, float width_m)
{
  const glm::vec3 half = box.half_extent();
  if (half.x <= 0.0f || half.y <= 0.0f || half.z <= 0.0f || width_m <= 0.0f)
    return qt::Mesh{};

  const glm::vec3 lo = box.lo;
  const glm::vec3 hi = box.hi;
  const float     dx = hi.x - lo.x;
  const float     dy = hi.y - lo.y;
  const float     dz = hi.z - lo.z;

  qt::Mesh out;
  auto add_face = [&](const glm::vec3& p0, const glm::vec3& a, const glm::vec3& b)
  {
    qt::Convex_polygon face;
    face.color    = color;
    face.vertices = {p0, p0 + a, p0 + a + b, p0 + b};
    append_mesh_(out, face_outline_mesh(face, width_m, 0.0f, color));
  };

  add_face({lo.x, lo.y, lo.z}, {dx, 0, 0}, {0, dy, 0});
  add_face({lo.x, lo.y, hi.z}, {0, dy, 0}, {dx, 0, 0});
  add_face({lo.x, lo.y, lo.z}, {0, 0, dz}, {dx, 0, 0});
  add_face({lo.x, hi.y, lo.z}, {dx, 0, 0}, {0, 0, dz});
  add_face({lo.x, lo.y, lo.z}, {0, dy, 0}, {0, 0, dz});
  add_face({hi.x, lo.y, lo.z}, {0, 0, dz}, {0, dy, 0});
  return out;
}

namespace
{
bool frustum_corners_(const glm::mat4& view_proj, glm::vec3 out[8])
{
  if (std::fabs(glm::determinant(view_proj)) < 1e-12f)
    return false;

  const glm::mat4 inv       = glm::inverse(view_proj);
  const float     ndc[8][3] = {
      {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f},
      {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, 1.0f},
  };

  for (int i = 0; i < 8; ++i)
  {
    const glm::vec4 h = inv * glm::vec4(ndc[i][0], ndc[i][1], ndc[i][2], 1.0f);
    if (!std::isfinite(h.w) || std::fabs(h.w) < 1e-8f)
      return false;

    out[i] = glm::vec3(h) / h.w;
    if (!std::isfinite(out[i].x) || !std::isfinite(out[i].y) || !std::isfinite(out[i].z))
      return false;
  }
  return true;
}

void frustum_quads_(const glm::vec3 c[8], const glm::vec3& color, qt::Convex_polygon out[6])
{
  const glm::vec3* n00         = &c[0];
  const glm::vec3* n10         = &c[1];
  const glm::vec3* n11         = &c[2];
  const glm::vec3* n01         = &c[3];
  const glm::vec3* f00         = &c[4];
  const glm::vec3* f10         = &c[5];
  const glm::vec3* f11         = &c[6];
  const glm::vec3* f01         = &c[7];
  const glm::vec3* verts[6][4] = {
      {n00, n10, n11, n01}, {f00, f01, f11, f10}, {n00, n01, f01, f00},
      {n10, f10, f11, n11}, {n00, f00, f10, n10}, {n01, n11, f11, f01},
  };

  for (int i = 0; i < 6; ++i)
  {
    out[i].color    = color;
    out[i].vertices = {*verts[i][0], *verts[i][1], *verts[i][2], *verts[i][3]};
  }
}
} // namespace

qt::Mesh frustum_overlay_mesh(const glm::mat4& view_proj, const glm::vec3& color)
{
  glm::vec3 corners[8];
  if (!frustum_corners_(view_proj, corners))
    return qt::Mesh{};

  qt::Convex_polygon faces[6];
  frustum_quads_(corners, color, faces);
  qt::Mesh out;
  for (const qt::Convex_polygon& face : faces)
    append_mesh_(out, qt::build_mesh({face}));
  return out;
}

qt::Mesh frustum_outline_mesh(const glm::mat4& view_proj, const glm::vec3& color, const glm::vec3& viewer_pos)
{
  glm::vec3 corners[8];
  if (!frustum_corners_(view_proj, corners))
    return qt::Mesh{};

  qt::Convex_polygon faces[6];
  frustum_quads_(corners, color, faces);
  qt::Mesh out;
  for (const qt::Convex_polygon& face : faces)
  {
    const glm::vec3 centroid = 0.25f * (face.vertices[0] + face.vertices[1] + face.vertices[2] + face.vertices[3]);
    append_mesh_(out, face_outline_mesh(face, hairline_width_m(glm::length(centroid - viewer_pos)), 0.0f, color));
  }
  return out;
}

namespace
{
bool portal_drawn_(const qt::Portal& portal, const std::vector<uint8_t>& drawn_leaf)
{
  const bool a_drawn = portal.leaf_a >= 0 && static_cast<size_t>(portal.leaf_a) < drawn_leaf.size() &&
                       drawn_leaf[static_cast<size_t>(portal.leaf_a)] != 0;
  const bool b_drawn = portal.leaf_b >= 0 && static_cast<size_t>(portal.leaf_b) < drawn_leaf.size() &&
                       drawn_leaf[static_cast<size_t>(portal.leaf_b)] != 0;
  return (a_drawn || b_drawn) && !portal.polygon.vertices.empty();
}

glm::vec3 portal_split_color_(const qt::Portal& portal, const glm::vec3& color,
                              const std::array<qt::Plane, qt::c_frustum_plane_count>* frustum, const glm::vec3& miss_color)
{
  if (frustum && !qt::polygon_in_frustum(portal.polygon, *frustum))
    return miss_color;
  else
    return color;
}
} // namespace

qt::Mesh active_portal_overlay_mesh(const std::vector<qt::Portal>& portals, const std::vector<uint8_t>& drawn_leaf,
                                const glm::vec3& color, float lift_m, const std::array<qt::Plane, qt::c_frustum_plane_count>* frustum,
                                const glm::vec3& miss_color)
{
  qt::Mesh out;
  for (const qt::Portal& portal : portals)
  {
    if (!portal_drawn_(portal, drawn_leaf))
      continue;

    qt::Convex_polygon poly = portal.polygon;
    poly.color          = portal_split_color_(portal, color, frustum, miss_color);
    append_mesh_(out, qt::build_mesh(overlay_lifted_polygons(poly, portal.plane.normal, lift_m)));
  }
  return out;
}

qt::Mesh active_portal_outline_mesh(const std::vector<qt::Portal>& portals, const std::vector<uint8_t>& drawn_leaf,
                                const glm::vec3& color, float lift_m, const glm::vec3& viewer_pos, float edge_pixels,
                                const std::array<qt::Plane, qt::c_frustum_plane_count>* frustum, const glm::vec3& miss_color)
{
  qt::Mesh out;
  for (const qt::Portal& portal : portals)
  {
    if (!portal_drawn_(portal, drawn_leaf))
      continue;

    glm::vec3 centroid(0.0f);
    for (const glm::vec3& v : portal.polygon.vertices)
      centroid += v;
    centroid *= 1.0f / static_cast<float>(portal.polygon.vertices.size());
    const glm::vec3 edge = portal_split_color_(portal, color, frustum, miss_color);
    append_mesh_(out, face_outline_mesh(portal.polygon, hairline_width_m(glm::length(centroid - viewer_pos), edge_pixels),
                                        lift_m, edge));
  }
  return out;
}

qt::Mesh hidden_leaf_outline_mesh(const std::vector<qt::Convex_polygon>& polygons, const glm::vec3& viewer_pos, float edge_pixels,
                              const glm::vec3& color, float lift_m)
{
  qt::Mesh out;
  if (edge_pixels <= 0.0f)
    return out;

  for (const qt::Convex_polygon& polygon : polygons)
  {
    if (polygon.vertices.size() < 3)
      continue;

    glm::vec3 centroid(0.0f);
    for (const glm::vec3& v : polygon.vertices)
      centroid += v;
    centroid *= 1.0f / static_cast<float>(polygon.vertices.size());
    append_mesh_(out, face_outline_mesh(polygon, hairline_width_m(glm::length(centroid - viewer_pos), edge_pixels), lift_m,
                                        color));
  }
  return out;
}

namespace
{

// The polygon's vertices without any that repeats its predecessor (a zero-length edge has no direction).
std::vector<glm::vec3> distinct_vertices_(const qt::Convex_polygon& polygon)
{
  std::vector<glm::vec3> out;
  out.reserve(polygon.vertices.size());
  for (const glm::vec3& v : polygon.vertices)
  {
    if (out.empty() || glm::length(v - out.back()) > c_min_edge_m)
      out.push_back(v);
  }
  if (out.size() > 1 && glm::length(out.front() - out.back()) <= c_min_edge_m)
    out.pop_back();
  return out;
}
} // namespace
