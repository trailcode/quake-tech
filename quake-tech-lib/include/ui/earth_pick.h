#pragma once

// Earth orbit pivot pick against a compiled tree or a polygon list.
// Include after the lesson's bsp_pick header so Bsp_pick_ray / pick functions are visible.
// Lesson 02 keeps its local polygon pick; lesson 12 uses earth_pick_pivot_z_plane.

#include <ui/earth_nav.h> // lesson 02

#include <glm/glm.hpp>

#include <vector>

namespace qt
{

namespace ui
{

// geometry_ready false: skip the tree pick and use the miss fallback (application node oracle not built yet).
template <typename Tree>
bool earth_pick_pivot_tree(const Tree& tree, const Earth_nav_state& state, const ImGuiIO& io, const glm::mat4& view_proj,
                           float mouse_x, float mouse_y, glm::vec3& out, bool geometry_ready = true)
{
  float ndc_x = 0.0f;
  float ndc_y = 0.0f;
  if (earth_mouse_ndc(io, mouse_x, mouse_y, ndc_x, ndc_y))
  {
    const Bsp_pick_ray ray = bsp_screen_ray(view_proj, ndc_x, ndc_y);
    Bsp_pick           pick;
    if (geometry_ready)
      pick = bsp_pick_polygon(tree, ray);

    return earth_pivot_from_hit(ray.origin, ray.direction, pick.polygon >= 0, pick.distance_m, state.orbit_pivot, out);
  }

  return false;
}

template <typename Polygon>
bool earth_pick_pivot_polygons(const std::vector<Polygon>& polygons, const Earth_nav_state& state, const ImGuiIO& io,
                               const glm::mat4& view_proj, float mouse_x, float mouse_y, glm::vec3& out)
{
  float ndc_x = 0.0f;
  float ndc_y = 0.0f;
  if (earth_mouse_ndc(io, mouse_x, mouse_y, ndc_x, ndc_y))
  {
    const Bsp_pick_ray ray  = bsp_screen_ray(view_proj, ndc_x, ndc_y);
    const Bsp_pick     pick = pick_polygon_list(polygons, ray);
    return earth_pivot_from_hit(ray.origin, ray.direction, pick.polygon >= 0, pick.distance_m, state.orbit_pivot, out);
  }

  return false;
}

} // namespace ui

} // namespace qt
