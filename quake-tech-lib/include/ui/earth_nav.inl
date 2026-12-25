// Template implementations for earth_nav.h (included only from that header).

#include "imgui.h"

#include <GLFW/glfw3.h>

#include <cmath>

namespace ui
{

template <typename CameraT>
void earth_nav_after_imgui(Earth_nav_state& state, CameraT& camera, GLFWwindow* window, const glm::mat4& view_proj,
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
    if (pick_pivot && pick_pivot(view_proj, io.MousePos.x, io.MousePos.y, hit))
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
    camera.zoom_toward(state.orbit_pivot, std::exp(-io.MouseWheel * 0.15f));
}

template <typename CameraT>
void earth_nav_keyboard_zoom(const Earth_nav_state& state, CameraT& camera, const ImGuiIO& io, bool mouse_captured,
                             bool key_w, bool key_s)
{
  if (mouse_captured || io.WantCaptureMouse || io.WantTextInput)
    return;

  const float zoom_dir = (key_w ? 1.0f : 0.0f) - (key_s ? 1.0f : 0.0f);
  if (zoom_dir != 0.0f)
    camera.zoom_toward(state.orbit_pivot, std::exp(-zoom_dir * 1.5f * io.DeltaTime));
}

} // namespace ui