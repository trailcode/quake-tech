#pragma once

// Earth orbit pivot pick against a compiled tree or a polygon list.
// Lesson 02 keeps its local polygon pick; lesson 12 uses earth_pick_pivot_z_plane.
// The templates below name Bsp_pick_ray at parse time, so this header includes the pick API.
// Lesson 04 keeps a local bsp_pick.h; later lessons use the library copy.

#if __has_include("bsp_pick.h")
#include "bsp_pick.h"
#else
#include <bsp/pick.h> // lesson 04
#endif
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

// Aux pane pivot from a polygon list (the application leaf mesh). Miss is a failed pick.
// Polygon is a template parameter so lesson 04 can include this header before pick_polygon_list exists.
template <typename Aux, typename Polygon>
bool earth_pick_pivot_aux_polygons(Aux& aux, const std::vector<Polygon>& polygons, float screen_x, float screen_y,
                                   glm::vec3& out)
{
  glm::vec3 origin, direction;
  if (aux.screen_ray(screen_x, screen_y, origin, direction))
  {
    Bsp_pick_ray ray;
    ray.origin          = origin;
    ray.direction       = direction;
    const Bsp_pick pick = pick_polygon_list(polygons, ray);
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

// Bind tree / polygon / aux pick context into the Earth callback signatures used by main.
template <typename Tree>
Earth_pivot_pick_fn earth_pick_pivot_tree_fn(const Tree& tree, const Earth_nav_state& state, const ImGuiIO& io,
                                             const bool* geometry_ready = nullptr)
{
  return [&tree, &state, &io, geometry_ready](const glm::mat4& view_proj, float mouse_x, float mouse_y,
                                              glm::vec3& out) -> bool
  {
    const bool ready = geometry_ready == nullptr || *geometry_ready;
    return earth_pick_pivot_tree(tree, state, io, view_proj, mouse_x, mouse_y, out, ready);
  };
}

template <typename Polygon>
Earth_pivot_pick_fn earth_pick_pivot_polygons_fn(const std::vector<Polygon>& polygons, const Earth_nav_state& state,
                                                 const ImGuiIO& io)
{
  return [&polygons, &state, &io](const glm::mat4& view_proj, float mouse_x, float mouse_y, glm::vec3& out) -> bool
  {
    return earth_pick_pivot_polygons(polygons, state, io, view_proj, mouse_x, mouse_y, out);
  };
}

template <typename Aux, typename Tree>
std::function<bool(float screen_x, float screen_y, glm::vec3& out)> earth_pick_pivot_aux_fn(
    Aux& aux, const Tree& tree, const bool* geometry_ready = nullptr)
{
  return [&aux, &tree, geometry_ready](float screen_x, float screen_y, glm::vec3& out) -> bool
  {
    const bool ready = geometry_ready == nullptr || *geometry_ready;
    return earth_pick_pivot_aux(aux, tree, screen_x, screen_y, out, ready);
  };
}

template <typename Aux, typename Polygon>
std::function<bool(float screen_x, float screen_y, glm::vec3& out)> earth_pick_pivot_aux_polygons_fn(
    Aux& aux, const std::vector<Polygon>& polygons)
{
  return [&aux, &polygons](float screen_x, float screen_y, glm::vec3& out) -> bool
  {
    return earth_pick_pivot_aux_polygons(aux, polygons, screen_x, screen_y, out);
  };
}

} // namespace ui

} // namespace qt
