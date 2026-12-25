// Lesson 03 split-view helpers (partition tint for the debug plane).

#include "partition_view.h"

#include "geom/plane.h"

#include <geom/polygon.h>

#include <glm/glm.hpp>

#include <utility>
#include <vector>

Plane split_plane(const Split_settings& settings, const std::vector<qt::Convex_polygon>& world)
{
  Plane plane;
  if (settings.use_polygon_plane)
    plane = plane_from_polygon(world[static_cast<size_t>(settings.polygon_index)]);
  else
  {
    glm::vec3 normal(0.0f);
    normal[settings.axis] = 1.0f;
    plane                 = plane_from_point_normal(normal * settings.offset, normal);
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