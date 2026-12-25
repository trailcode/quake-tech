// Template implementations for earth_nav.h (included only from that header).

#include "imgui.h"
#include <ui/nav_cursor.h> // lesson 02

#include <GLFW/glfw3.h>

#include <cmath>

namespace qt
{

namespace ui
{
namespace
{

template <typename CameraT>
glm::mat4 earth_nav_view_proj_(const CameraT& camera, float aspect)
{
  return camera.projection(aspect) * camera.view();
}

template <typename CameraT>
glm::vec3 earth_nav_zoom_pivot_(Earth_nav_state& state, CameraT& camera, float aspect, float mouse_x, float mouse_y,
                               const Earth_pivot_pick_fn& pick_pivot)
{
  glm::vec3 hit;
  const glm::mat4 vp = earth_nav_view_proj_(camera, aspect);
  if (pick_pivot && pick_pivot(vp, mouse_x, mouse_y, hit))
  {
    state.orbit_pivot = hit;
    return hit;
  }

  return state.orbit_pivot;
}

} // namespace

template <typename CameraT>
void earth_nav_after_imgui(Earth_nav_state& state, CameraT& camera, GLFWwindow* window, float aspect,
                           bool& mouse_captured, double& last_cursor_x, double& last_cursor_y,
                           const Earth_pivot_pick_fn& pick_pivot)
{
  ImGuiIO& io = ImGui::GetIO();
  if (mouse_captured)
    return;

  if (!io.WantCaptureMouse && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
  {
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwGetCursorPos(window, &last_cursor_x, &last_cursor_y);
    mouse_captured        = true;
    state.orbit_lmb_down  = false;
    state.orbit_rmb_down  = false;
    state.orbit_lmb_moved = false;
    return;
  }

  if (io.WantCaptureMouse)
    return;

  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
  {
    state.orbit_lmb_down   = true;
    state.orbit_lmb_moved  = false;
    state.orbit_last_mouse = io.MousePos;
    glm::vec3 hit;
    const glm::mat4 vp = earth_nav_view_proj_(camera, aspect);
    if (pick_pivot && pick_pivot(vp, io.MousePos.x, io.MousePos.y, hit))
      state.orbit_pivot = hit;
  }

  if (state.orbit_lmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Left))
  {
    const float dx = io.MousePos.x - state.orbit_last_mouse.x;
    const float dy = io.MousePos.y - state.orbit_last_mouse.y;
    if (dx * dx + dy * dy > 4.0f)
      state.orbit_lmb_moved = true;

    if (state.orbit_lmb_moved)
      camera.orbit_around(state.orbit_pivot, dx, dy);
    state.orbit_last_mouse = io.MousePos;
  }

  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    state.orbit_lmb_down = false;

  if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
  {
    state.orbit_rmb_down   = true;
    state.orbit_last_mouse = io.MousePos;
  }

  if (state.orbit_rmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Right))
  {
    const float dx   = io.MousePos.x - state.orbit_last_mouse.x;
    const float dy   = io.MousePos.y - state.orbit_last_mouse.y;
    const float dist = std::max(CameraT::c_orbit_min_distance_m, glm::length(camera.position - state.orbit_pivot));
    camera.pan_along_view(state.orbit_pivot, dx, dy, 0.0015f * dist);
    state.orbit_last_mouse = io.MousePos;
  }

  if (ImGui::IsMouseReleased(ImGuiMouseButton_Right))
    state.orbit_rmb_down = false;

  if (io.MouseWheel != 0.0f)
  {
    const glm::vec3 pivot =
        earth_nav_zoom_pivot_(state, camera, aspect, io.MousePos.x, io.MousePos.y, pick_pivot);
    camera.zoom_toward(pivot, std::exp(-io.MouseWheel * 0.15f));
  }
}

template <typename CameraT>
void earth_nav_keyboard_zoom(Earth_nav_state& state, CameraT& camera, const ImGuiIO& io, float aspect,
                             bool mouse_captured, bool key_w, bool key_s, const Earth_pivot_pick_fn& pick_pivot)
{
  if (mouse_captured || io.WantCaptureMouse || io.WantTextInput)
    return;

  const float zoom_dir = (key_w ? 1.0f : 0.0f) - (key_s ? 1.0f : 0.0f);
  if (zoom_dir == 0.0f)
    return;

  const glm::vec3 pivot = earth_nav_zoom_pivot_(state, camera, aspect, io.MousePos.x, io.MousePos.y, pick_pivot);
  camera.zoom_toward(pivot, std::exp(-zoom_dir * 1.5f * io.DeltaTime));
}

template <typename CameraT>
void earth_nav_draw_feedback(const Earth_nav_state& state, const CameraT& camera, float aspect, bool mouse_captured)
{
  Nav_cursor_kind nav_kind = Nav_cursor_kind::None;
  if (!mouse_captured && state.orbit_lmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Left))
    nav_kind = Nav_cursor_kind::Orbit;
  else if (!mouse_captured && state.orbit_rmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Right))
    nav_kind = Nav_cursor_kind::Pan;
  if (nav_kind == Nav_cursor_kind::None)
    return;

  ImGuiIO& io = ImGui::GetIO();
  if (nav_kind == Nav_cursor_kind::Orbit)
  {
    const glm::mat4 view_proj  = earth_nav_view_proj_(camera, aspect);
    const glm::vec4 pivot_clip = view_proj * glm::vec4(state.orbit_pivot, 1.0f);
    if (pivot_clip.w > 1.0e-4f)
    {
      const float inv_w = 1.0f / pivot_clip.w;
      qt::draw_pivot_marker(ImVec2((pivot_clip.x * inv_w * 0.5f + 0.5f) * io.DisplaySize.x,
                                   (0.5f - pivot_clip.y * inv_w * 0.5f) * io.DisplaySize.y));
    }
  }
  qt::draw_nav_cursor(nav_kind, io.MousePos);
}

} // namespace ui

} // namespace qt
