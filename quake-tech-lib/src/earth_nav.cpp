// Earth navigation helpers shared by tutorial mains and quake-tech.
// Templates stay in earth_nav.inl; this file holds the non-template pick glue.

#include <ui/earth_nav.h> // lesson 02

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <cmath>

namespace qt
{

namespace ui
{

bool earth_mouse_ndc(const ImGuiIO& io, float mouse_x, float mouse_y, float& ndc_x, float& ndc_y)
{
  if (io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f)
  {
    ndc_x = 2.0f * mouse_x / io.DisplaySize.x - 1.0f;
    ndc_y = 1.0f - 2.0f * mouse_y / io.DisplaySize.y;
    return true;
  }

  return false;
}

bool earth_pivot_from_hit(const glm::vec3& origin, const glm::vec3& direction, bool hit, float distance_m,
                          const glm::vec3& orbit_pivot, glm::vec3& out)
{
  if (hit)
  {
    out = origin + direction * distance_m;
    return true;
  }

  // Sky or a gap: keep the pivot under the cursor, at the distance of the old pivot.
  out = origin + direction * std::max(1.0f, glm::length(orbit_pivot - origin));
  return true;
}

bool earth_pick_pivot_z_plane(const Earth_nav_state& state, const ImGuiIO& io, const glm::mat4& view_proj, float mouse_x,
                              float mouse_y, glm::vec3& out)
{
  float ndc_x = 0.0f;
  float ndc_y = 0.0f;
  if (!earth_mouse_ndc(io, mouse_x, mouse_y, ndc_x, ndc_y))
    return false;

  const glm::mat4 inv    = glm::inverse(view_proj);
  glm::vec4       near_h = inv * glm::vec4(ndc_x, ndc_y, 0.0f, 1.0f);
  glm::vec4       far_h  = inv * glm::vec4(ndc_x, ndc_y, 1.0f, 1.0f);
  near_h /= near_h.w;
  far_h /= far_h.w;
  const glm::vec3 origin = glm::vec3(near_h);
  const glm::vec3 dir    = glm::normalize(glm::vec3(far_h) - origin);
  if (std::fabs(dir.z) < 1.0e-6f)
    return false;

  const float t = (state.orbit_pivot.z - origin.z) / dir.z;
  if (t < 0.0f)
    return false;

  out = origin + dir * t;
  return true;
}

Earth_pivot_pick_fn earth_pick_pivot_z_plane_fn(const Earth_nav_state& state, const ImGuiIO& io)
{
  return [&state, &io](const glm::mat4& view_proj, float mouse_x, float mouse_y, glm::vec3& out) -> bool
  {
    return earth_pick_pivot_z_plane(state, io, view_proj, mouse_x, mouse_y, out);
  };
}

} // namespace ui

} // namespace qt
