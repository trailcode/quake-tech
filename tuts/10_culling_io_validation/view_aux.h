#pragma once

// Dockable ImGui pane that shows the Aux display texture after SSAO and bloom. Earth-style orbit only (no FPV).
// The app draws the same mesh / overlays / fill ranges as the main view into begin_pass / end_pass.

#include <geom/aabb.h>     // lesson 03
#include <render/camera.h> // lesson 02

#include <webgpu/webgpu.h>

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <string>

class View_aux
{
public:
  bool init(WGPUDevice device, WGPUTextureFormat color_format, std::string& error);
  void shutdown();

  // Place the camera outside the world AABB looking toward its center.
  void reset_camera(const qt::Aabb& world);

  // Follow mode: call once per frame with the player position. The aux camera and its orbit pivot move by the
  // player's motion, so the player stays at the same place in the pane. Moving the camera by hand still works.
  void follow(const glm::vec3& player_position);

  // ImGui window: resize the offscreen target to the content region, show the last frame's color,
  // and apply Google Earth orbit / pan / zoom only while the pointer is over the image (not FPV).
  // pick_pivot (optional): on LMB click, map screen coords to a world pivot for orbit. RMB pan uses the same
  // pick; a miss hits the world AABB XY plane at its center Z, then a ray at the old pivot distance.
  void draw_gui(const char* title, bool enable_nav,
                const std::function<bool(float screen_x, float screen_y, glm::vec3& out)>& pick_pivot = {});

  bool              open() const { return m_open; }
  bool&             open() { return m_open; }
  bool              show_frustum() const { return m_show_frustum; }
  bool&             show_frustum() { return m_show_frustum; }
  bool              show_frustum_wireframe() const { return m_show_frustum_wireframe; }
  bool&             show_frustum_wireframe() { return m_show_frustum_wireframe; }
  bool              show_frustum_fill() const { return m_show_frustum_fill; }
  bool&             show_frustum_fill() { return m_show_frustum_fill; }
  float             frustum_alpha() const { return m_frustum_alpha; }
  float&            frustum_alpha() { return m_frustum_alpha; }
  bool              show_active_portals() const { return m_show_active_portals; }
  bool&             show_active_portals() { return m_show_active_portals; }
  float             portal_edge_px() const { return m_portal_edge_px; }
  float&            portal_edge_px() { return m_portal_edge_px; }
  bool              show_hidden_leaves() const { return m_show_hidden_leaves; }
  bool&             show_hidden_leaves() { return m_show_hidden_leaves; }
  glm::vec3&        hidden_leaf_color() { return m_hidden_leaf_color; }
  const glm::vec3&  hidden_leaf_color() const { return m_hidden_leaf_color; }
  float&            hidden_leaf_alpha() { return m_hidden_leaf_alpha; }
  float             hidden_leaf_alpha() const { return m_hidden_leaf_alpha; }
  bool              show_hidden_leaf_outlines() const { return m_show_hidden_leaf_outlines; }
  bool&             show_hidden_leaf_outlines() { return m_show_hidden_leaf_outlines; }
  glm::vec3&        hidden_leaf_outline_color() { return m_hidden_leaf_outline_color; }
  const glm::vec3&  hidden_leaf_outline_color() const { return m_hidden_leaf_outline_color; }
  float&            hidden_leaf_outline_px() { return m_hidden_leaf_outline_px; }
  float             hidden_leaf_outline_px() const { return m_hidden_leaf_outline_px; }
  bool              follow_player() const { return m_follow_player; }
  bool&             follow_player() { return m_follow_player; }
  bool              back_face_cull() const { return m_back_face_cull; }
  bool&             back_face_cull() { return m_back_face_cull; }
  bool              hovered() const { return m_hovered; }
  qt::Camera&       camera() { return m_camera; }
  const qt::Camera& camera() const { return m_camera; }

  uint32_t width() const { return m_width; }
  uint32_t height() const { return m_height; }
  bool     has_target() const
  {
    return m_color_view != nullptr && m_depth_view != nullptr && m_display_view != nullptr && m_width > 0 && m_height > 0;
  }
  WGPUTextureView color_view() const { return m_color_view; }
  WGPUTextureView depth_view() const { return m_depth_view; }
  WGPUTextureView display_view() const { return m_display_view; }

  glm::mat4 view_proj() const;

  // Ray for a pixel inside the image (ImGui screen coords). False if the point is outside the image.
  bool screen_ray(float screen_x, float screen_y, glm::vec3& origin, glm::vec3& direction) const;

  // Begin a clear+store color+depth pass into the offscreen target. Null if there is no target yet.
  WGPURenderPassEncoder begin_pass(WGPUCommandEncoder encoder, const glm::vec4& clear_color);
  void                  end_pass(WGPURenderPassEncoder pass);

private:
  void release_targets_();
  bool resize_targets_(uint32_t width, uint32_t height, std::string& error);
  bool image_ray_(float screen_x, float screen_y, glm::vec3& origin, glm::vec3& direction) const;
  bool hit_plane_(float screen_x, float screen_y, const glm::vec3& normal, float plane_d, glm::vec3& out) const;
  void begin_pan_(float screen_x, float screen_y,
                  const std::function<bool(float screen_x, float screen_y, glm::vec3& out)>& pick_pivot);
  void drag_pan_(float screen_x, float screen_y, float dx, float dy);

  WGPUDevice        m_device{nullptr};
  WGPUTextureFormat m_color_format{WGPUTextureFormat_Undefined};

  WGPUTexture     m_color_texture{nullptr};
  WGPUTextureView m_color_view{nullptr};
  WGPUTexture     m_depth_texture{nullptr};
  WGPUTextureView m_depth_view{nullptr};
  WGPUTexture     m_display_texture{nullptr};
  WGPUTextureView m_display_view{nullptr};
  uint32_t        m_width{0};
  uint32_t        m_height{0};

  qt::Camera m_camera;
  glm::vec3  m_orbit_pivot{0.0f};
  bool       m_orbit_lmb_down{false};
  bool       m_orbit_rmb_down{false};
  bool       m_orbit_lmb_moved{false};
  float      m_orbit_last_x{0.0f};
  float      m_orbit_last_y{0.0f};
  bool       m_pan_grab_ok{false};
  glm::vec3  m_pan_grab{0.0f};
  glm::vec3  m_pan_plane_n{0.0f, 0.0f, 1.0f};
  float      m_pan_plane_d{0.0f};

  bool m_open{true};

  bool m_follow_player{true};
  bool m_back_face_cull{true};

  bool m_follow_valid{false};

  glm::vec3 m_follow_last{0.0f};
  bool      m_show_frustum{true};
  bool      m_show_frustum_wireframe{true};
  bool      m_show_frustum_fill{true};
  float     m_frustum_alpha{0.18f};
  bool      m_show_active_portals{true};
  float     m_portal_edge_px{2.5f};
  bool      m_show_hidden_leaves{false};
  glm::vec3 m_hidden_leaf_color{0.25f, 0.45f, 0.95f};
  float     m_hidden_leaf_alpha{0.35f};
  bool      m_show_hidden_leaf_outlines{false};
  glm::vec3 m_hidden_leaf_outline_color{0.70f, 0.88f, 1.00f};
  float     m_hidden_leaf_outline_px{2.0f};
  qt::Aabb  m_world{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}};
  bool      m_hovered{false};
  float     m_image_min_x{0.0f};
  float     m_image_min_y{0.0f};
  float     m_image_size_x{0.0f};
  float     m_image_size_y{0.0f};
};
