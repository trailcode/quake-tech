// Lesson 03 split-view helpers (partition tint for the debug plane).

#include "partition_view.h"

#include "geom/plane.h"

#include <geom/mesh.h> // lesson 02
#include <geom/polygon.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cassert>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
constexpr float c_split_plane_box_scale = 1.5f;
constexpr float c_tilt_35_rad           = glm::radians(35.0f);

bool      clip_to_front_(const Plane& plane, qt::Convex_polygon& polygon);
glm::vec3 rotate_about_axis_(const glm::vec3& v, const glm::vec3& axis, float radians);
glm::vec3 tilt_normal_35_(int axis);
} // namespace

Plane split_plane(const Split_settings& settings, const std::vector<qt::Convex_polygon>& world)
{
  Plane plane;
  if (settings.use_polygon_plane)
    plane = plane_from_polygon(world[static_cast<size_t>(settings.polygon_index)]);
  else
  {
    glm::vec3 normal(0.0f);
    if (settings.plane < c_split_plane_tilt_35)
      normal[settings.plane] = 1.0f;
    else
      normal = tilt_normal_35_(0);
    plane = plane_from_point_normal(normal * settings.offset, normal);
  }
  return settings.flip ? flip_plane(plane) : plane;
}

std::vector<qt::Convex_polygon> build_shown_polygons(const Split_settings& settings, const std::vector<qt::Convex_polygon>& world,
                                                 Polygon_partition& partition_out)
{
  if (!settings.enabled)
  {
    partition_out = Polygon_partition{};
    return world;
  }

  partition_out = partition_polygons(split_plane(settings, world), world);

  constexpr float c_tint_strength = 0.65f;
  const glm::vec3 c_front_tint(0.20f, 0.45f, 1.00f);
  const glm::vec3 c_back_tint(1.00f, 0.55f, 0.15f);
  const glm::vec3 c_on_tint(1.00f, 1.00f, 1.00f);

  std::vector<qt::Convex_polygon> shown;
  shown.reserve(partition_out.front.size() + partition_out.back.size() + partition_out.on.size());

  auto append_tinted = [&](const std::vector<qt::Convex_polygon>& polys, const glm::vec3& tint)
  {
    for (qt::Convex_polygon poly : polys)
    {
      poly.color = glm::mix(poly.color, tint, c_tint_strength);
      shown.push_back(std::move(poly));
    }
  };

  append_tinted(partition_out.front, c_front_tint);
  append_tinted(partition_out.back, c_back_tint);
  append_tinted(partition_out.on, c_on_tint);
  return shown;
}

void polygon_bounds(const std::vector<qt::Convex_polygon>& polygons, glm::vec3& box_min, glm::vec3& box_max)
{
  assert(!polygons.empty() && !polygons[0].vertices.empty() && "polygon_bounds needs at least one vertex");
  box_min = polygons[0].vertices[0];
  box_max = box_min;
  for (const qt::Convex_polygon& polygon : polygons)
    for (const glm::vec3& v : polygon.vertices)
    {
      box_min = glm::min(box_min, v);
      box_max = glm::max(box_max, v);
    }
}

qt::Mesh split_plane_overlay_mesh(const Plane& plane, const std::vector<qt::Convex_polygon>& world, const glm::vec3& color)
{
  glm::vec3 box_min;
  glm::vec3 box_max;
  polygon_bounds(world, box_min, box_max);

  const glm::vec3 center = 0.5f * (box_min + box_max);
  const glm::vec3 half   = 0.5f * c_split_plane_box_scale * (box_max - box_min);
  box_min                = center - half;
  box_max                = center + half;

  // A basis (u, v) in the plane with u x v = normal, so the square below is counterclockwise seen from the front.
  const glm::vec3 n      = plane.normal;
  const glm::vec3 helper = std::fabs(n.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 u      = glm::normalize(glm::cross(helper, n));
  const glm::vec3 v      = glm::cross(n, u);

  // The square is centered on the box's center projected onto the plane. Projection never moves a point farther
  // from the center, so a half-size equal to the box diagonal covers the box.
  const glm::vec3    foot = center - n * plane.signed_distance(center);
  const float        diag = glm::length(box_max - box_min);
  qt::Convex_polygon square;
  square.vertices = {foot - diag * u - diag * v, foot + diag * u - diag * v, foot + diag * u + diag * v,
                     foot - diag * u + diag * v};
  square.color    = color;

  // Clip to the box: each of its six faces is a half-space (the front side is inside).
  for (int axis = 0; axis < 3; ++axis)
  {
    glm::vec3 e(0.0f);
    e[axis] = 1.0f;
    if (!clip_to_front_(Plane{e, box_min[axis]}, square) || !clip_to_front_(Plane{-e, -box_max[axis]}, square))
      return qt::Mesh{};
  }
  if (square.vertices.size() < 3 || square.area() < 1e-6f)
    return qt::Mesh{};

  qt::Mesh mesh = qt::build_mesh({square});
  mesh.triangle_indices.clear();
  return mesh;
}

namespace
{
bool clip_to_front_(const Plane& plane, qt::Convex_polygon& polygon)
{
  const Polygon_class cls = classify_polygon(plane, polygon);
  if (cls == Polygon_class::Front || cls == Polygon_class::On)
    return true;

  if (cls == Polygon_class::Back)
    return false;

  polygon = split_polygon(plane, polygon).front;
  return polygon.vertices.size() >= 3;
}

glm::vec3 rotate_about_axis_(const glm::vec3& v, const glm::vec3& axis, float radians)
{
  return glm::vec3(glm::rotate(glm::mat4(1.0f), radians, axis) * glm::vec4(v, 0.0f));
}

glm::vec3 tilt_normal_35_(int axis)
{
  glm::vec3 normal(0.0f);
  normal[axis] = 1.0f;
  // 35 deg about X, then Y, then Z. Starting from +X this leaves every component well away from zero.
  normal = rotate_about_axis_(normal, glm::vec3(1.0f, 0.0f, 0.0f), c_tilt_35_rad);
  normal = rotate_about_axis_(normal, glm::vec3(0.0f, 1.0f, 0.0f), c_tilt_35_rad);
  normal = rotate_about_axis_(normal, glm::vec3(0.0f, 0.0f, 1.0f), c_tilt_35_rad);
  return glm::normalize(normal);
}
} // namespace
