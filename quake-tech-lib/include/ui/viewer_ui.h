#pragma once

// Shared viewer input and ImGui panels (lesson 02+). Node BSP, Leaf BSP, and CSG widgets live in viewer_world.

#include <ui/earth_nav.h> // lesson 02

#include "imgui.h"

#include <glm/glm.hpp>

#include <functional>

struct GLFWwindow;

namespace qt
{

namespace ui
{

struct Viewer_camera_panel
{
  float       fly_speed_max    = 30.0f;
  bool*       collide          = nullptr; // null: lesson has no wall collision UI
  bool*       collide_disabled = nullptr; // non-null: disable the checkbox while *collide_disabled
  const char* collide_tooltip  = nullptr;
  bool        show_aux_help    = false;
  const char* lock_help        = nullptr;
};

struct Viewer_ssao_panel
{
  bool*  enabled  = nullptr;
  float* radius_m = nullptr;
  float* bias_m   = nullptr;
  float* strength = nullptr;
};

// Per-run ImGui panel and FPV / earth-nav input (not saved in the per-exe settings .ini).
struct Viewer_session
{
  bool   camera_open    = true;
  bool   render_open    = true;
  bool   show_demo      = false;
  bool   mouse_captured = false;
  bool   esc_was_down   = false;
  double last_cursor_x  = 0.0;
  double last_cursor_y  = 0.0;
};

struct Viewer_menu
{
  bool*                 tree_open         = nullptr;
  bool*                 tree_options_open = nullptr;
  bool*                 aux_open          = nullptr;
  bool*                 colors_open       = nullptr;
  bool*                 camera_open       = nullptr;
  bool*                 render_open       = nullptr;
  bool*                 split_plane_open  = nullptr;
  bool*                 node_bsp_open     = nullptr;
  bool*                 leaf_bsp_open     = nullptr;
  bool*                 csg_open          = nullptr;
  bool*                 portals_pvs_open  = nullptr;
  bool*                 show_demo         = nullptr;
  std::function<void()> save_world;
  std::function<void()> load_world;
};

bool viewer_key_down(GLFWwindow* window, int key);

// Esc while FPV restores the free cursor. Updates esc_was_down.
void viewer_release_fpv_on_esc(GLFWwindow* window, bool& mouse_captured, bool& esc_was_down);

void viewer_draw_main_menu(const Viewer_menu& menu);

void viewer_begin_world_window(const ImGuiIO& io, float height = 200.0f);

template <typename Camera_input>
Camera_input viewer_read_camera_input(GLFWwindow* window, const ImGuiIO& io, bool mouse_captured, double& last_cursor_x,
                                      double& last_cursor_y);

template <typename Camera>
void viewer_draw_camera_panel(bool& camera_open, Camera& camera, Earth_nav_state& earth, GLFWwindow* window,
                              bool& mouse_captured, double& last_cursor_x, double& last_cursor_y,
                              const Viewer_camera_panel& opts);

template <typename Renderer, typename Draw_options>
void viewer_draw_render_panel(bool& render_open, Draw_options& draw_opts, Renderer& renderer, glm::vec4& clear_color,
                              const Viewer_ssao_panel* ssao = nullptr);

template <typename Camera, typename Camera_input>
void viewer_apply_earth_and_camera(Earth_nav_state& earth, Camera& camera, GLFWwindow* window, float aspect,
                                   bool& mouse_captured, double& last_cursor_x, double& last_cursor_y,
                                   const Earth_pivot_pick_fn& pick_pivot, const ImGuiIO& io, const Camera_input& cam_input);

} // namespace ui

} // namespace qt

#include "viewer_ui.inl"
