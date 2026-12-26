#pragma once

// Free-mouse Google Earth navigation (lesson 02). Call earth_nav_after_imgui once per frame after all ImGui
// windows so io.WantCaptureMouse reflects whether the pointer is over UI or the 3D view.

#include "imgui.h"

#include <glm/glm.hpp>

#include <functional>

struct GLFWwindow;

namespace qt
{

namespace ui
{

struct Earth_nav_state
{
  glm::vec3 orbit_pivot{5.0f, 3.0f, 0.0f};
  bool      orbit_lmb_down{false};
  bool      orbit_rmb_down{false};
  bool      orbit_lmb_moved{false};
  ImVec2    orbit_last_mouse{0.0f, 0.0f};
};

using Earth_pivot_pick_fn =
    std::function<bool(const glm::mat4& view_proj, float mouse_x, float mouse_y, glm::vec3& out)>;

// Mouse pixels to NDC. False when the display size is empty.
bool earth_mouse_ndc(const ImGuiIO& io, float mouse_x, float mouse_y, float& ndc_x, float& ndc_y);

// Hit: pivot at distance_m along the ray. Miss: keep the pivot under the cursor at the old distance.
bool earth_pivot_from_hit(const glm::vec3& origin, const glm::vec3& direction, bool hit, float distance_m,
                          const glm::vec3& orbit_pivot, glm::vec3& out);

// Lesson 12 floor pick: intersect the ray with z = orbit_pivot.z.
bool earth_pick_pivot_z_plane(const Earth_nav_state& state, const ImGuiIO& io, const glm::mat4& view_proj, float mouse_x,
                              float mouse_y, glm::vec3& out);

// Bind the floor pick into Earth_pivot_pick_fn.
Earth_pivot_pick_fn earth_pick_pivot_z_plane_fn(const Earth_nav_state& state, const ImGuiIO& io);

template <typename CameraT>
void earth_nav_after_imgui(Earth_nav_state& state, CameraT& camera, GLFWwindow* window, float aspect,
                           bool& mouse_captured, double& last_cursor_x, double& last_cursor_y,
                           const Earth_pivot_pick_fn& pick_pivot);

template <typename CameraT>
void earth_nav_keyboard_zoom(Earth_nav_state& state, CameraT& camera, const ImGuiIO& io, float aspect,
                             bool mouse_captured, bool key_w, bool key_s, const Earth_pivot_pick_fn& pick_pivot);

// Orbit / pan glyphs; pivot diamond only while orbiting (not while panning). After earth_nav and camera.update.
template <typename CameraT>
void earth_nav_draw_feedback(const Earth_nav_state& state, const CameraT& camera, float aspect, bool mouse_captured);

} // namespace ui

} // namespace qt

#include "earth_nav.inl"
