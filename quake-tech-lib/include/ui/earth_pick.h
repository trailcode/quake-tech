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

// Aux pane pivot: miss is a failed pick (the aux camera keeps its old pivot).
template <typename Aux, typename Tree>
bool earth_pick_pivot_aux(Aux& aux, const Tree& tree, float screen_x, float screen_y, glm::vec3& out,
                          bool geometry_ready = true)
{
  glm::vec3 origin, direction;
  if (aux.screen_ray(screen_x, screen_y, origin, direction) && geometry_ready)
  {
    Bsp_pick_ray ray;
    ray.origin          = origin;
    ray.direction       = direction;
    const Bsp_pick pick = bsp_pick_polygon(tree, ray);
    if (pick.polygon >= 0)
    {
      out = origin + direction * pick.distance_m;
      return true;
    }
  }

  return false;
}

// Free-mouse hover pick for the main view. Empty pick when FPV, ImGui wants the mouse, or geometry is not ready.
template <typename Tree>
Bsp_pick viewer_hover_pick(const Tree& tree, const ImGuiIO& io, bool mouse_captured, const glm::mat4& view_proj,
                           bool geometry_ready = true)
{
  Bsp_pick pick;
  if (geometry_ready && !mouse_captured && !io.WantCaptureMouse && ImGui::IsMousePosValid() && io.DisplaySize.x > 0.0f &&
      io.DisplaySize.y > 0.0f)
  {
    float ndc_x = 0.0f;
    float ndc_y = 0.0f;
    earth_mouse_ndc(io, io.MousePos.x, io.MousePos.y, ndc_x, ndc_y);
    pick = bsp_pick_polygon(tree, bsp_screen_ray(view_proj, ndc_x, ndc_y));
  }

  return pick;
}

} // namespace ui

} // namespace qt
