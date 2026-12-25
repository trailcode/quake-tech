#include "csg_brush.h"

#include "csg_fixture.h"
#include <geom/plane.h> // lesson 03

#include <algorithm>
#include <cmath>

namespace
{
constexpr float c_min_area = 1.0e-6f;

void transform_faces_(std::vector<qt::Convex_polygon>& faces, const glm::mat4& transform)
{
  const float det = transform[0][0] * (transform[1][1] * transform[2][2] - transform[2][1] * transform[1][2]) -
                    transform[1][0] * (transform[0][1] * transform[2][2] - transform[2][1] * transform[0][2]) +
                    transform[2][0] * (transform[0][1] * transform[1][2] - transform[1][1] * transform[0][2]);
  for (qt::Convex_polygon& face : faces)
  {
    for (glm::vec3& v : face.vertices)
    {
      const glm::vec4 h = transform * glm::vec4(v, 1.0f);
      v                 = glm::vec3(h) / h.w;
    }
    // A reflection flips winding relative to the geometric normal; restore CCW-from-front.
    if (det < 0.0f)
      std::reverse(face.vertices.begin(), face.vertices.end());
  }
}

void compute_bounds_(Csg_brush& brush)
{
  bool first = true;
  for (const qt::Convex_polygon& face : brush.faces)
  {
    for (const glm::vec3& v : face.vertices)
    {
      if (first)
      {
        brush.bounds_min = v;
        brush.bounds_max = v;
        first            = false;
      }
      else
      {
        brush.bounds_min = glm::min(brush.bounds_min, v);
        brush.bounds_max = glm::max(brush.bounds_max, v);
      }
    }
  }
  if (first)
  {
    brush.bounds_min = glm::vec3(0.0f);
    brush.bounds_max = glm::vec3(0.0f);
  }
}

void drop_degenerate_(std::vector<qt::Convex_polygon>& faces, std::vector<Csg_face_attr>& attrs)
{
  std::vector<qt::Convex_polygon> kept_faces;
  std::vector<Csg_face_attr>  kept_attrs;
  kept_faces.reserve(faces.size());
  kept_attrs.reserve(attrs.size());
  for (size_t i = 0; i < faces.size(); ++i)
  {
    if (faces[i].vertices.size() < 3 || faces[i].area() < c_min_area)
      continue;
    else
    {
      kept_faces.push_back(faces[i]);
      if (i < attrs.size())
        kept_attrs.push_back(attrs[i]);
      else
        kept_attrs.push_back({});
    }
  }
  faces.swap(kept_faces);
  attrs.swap(kept_attrs);
}
} // namespace

Csg_brush csg_brush_box(const glm::vec3& min, const glm::vec3& max, const glm::mat4& transform, int32_t brush_id)
{
  Csg_box box;
  box.min = min;
  box.max = max;
  std::vector<qt::Convex_polygon> faces = csg_box_faces(box);
  std::vector<Csg_face_attr>  attrs;
  attrs.reserve(faces.size());
  for (int32_t i = 0; i < static_cast<int32_t>(faces.size()); ++i)
    attrs.push_back({brush_id, i});

  Csg_brush brush;
  brush.transform = transform;
  brush.faces     = std::move(faces);
  brush.face_attr = std::move(attrs);
  csg_brush_rebuild(brush);
  return brush;
}

Csg_brush csg_brush_from_faces(std::vector<qt::Convex_polygon> faces, const glm::mat4& transform, int32_t brush_id)
{
  std::vector<Csg_face_attr> attrs;
  attrs.reserve(faces.size());
  for (int32_t i = 0; i < static_cast<int32_t>(faces.size()); ++i)
    attrs.push_back({brush_id, i});

  Csg_brush brush;
  brush.transform = transform;
  brush.faces     = std::move(faces);
  brush.face_attr = std::move(attrs);
  csg_brush_rebuild(brush);
  return brush;
}

void csg_brush_rebuild(Csg_brush& brush)
{
  if (brush.transform != glm::mat4(1.0f))
  {
    transform_faces_(brush.faces, brush.transform);
    brush.transform = glm::mat4(1.0f);
  }
  drop_degenerate_(brush.faces, brush.face_attr);
  compute_bounds_(brush);
  brush.tree = qt::compile_bsp_node(brush.faces);
}

qt::Bsp_tree csg_copy_tree(const qt::Bsp_tree& tree)
{
  return tree; // vectors copy; nodes hold indices only
}

bool csg_bounds_overlap(const glm::vec3& a_min, const glm::vec3& a_max, const glm::vec3& b_min, const glm::vec3& b_max)
{
  return a_min.x <= b_max.x + qt::c_plane_epsilon && a_max.x >= b_min.x - qt::c_plane_epsilon &&
         a_min.y <= b_max.y + qt::c_plane_epsilon && a_max.y >= b_min.y - qt::c_plane_epsilon &&
         a_min.z <= b_max.z + qt::c_plane_epsilon && a_max.z >= b_min.z - qt::c_plane_epsilon;
}
