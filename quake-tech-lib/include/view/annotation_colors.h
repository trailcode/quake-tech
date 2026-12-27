#pragma once

// Highlight colors, and how far overlays sit off coplanar geometry so they do not fight it for depth.
// Shared by the application and tutorials from lesson 04. Lessons 04-09 still use a green frustum
// default and alpha 0.12 in tutNN.cpp. Portal wires default to blue and stay editable in Annotation colors.
// Hovering a wall face tints that plane's initial portal wire green; Annotation colors Portal (hover) edits it.
// Highlight glow blooms those wires, the face outline, and from lesson 10 the Aux active portal edges.
// Thickness is in pixels or points; points scale with the window content scale at 96 dpi.

#include <glm/glm.hpp>

namespace qt
{

namespace view
{

inline const glm::vec3 c_def_plane_color              = glm::vec3(1.0f, 0.9f, 0.1f);
inline const glm::vec3 c_def_face_color               = glm::vec3(1.0f, 0.35f, 0.85f);
inline const glm::vec3 c_def_outline_color            = glm::vec3(1.0f, 1.0f, 1.0f);
inline const glm::vec3 c_def_solid_cell_color         = glm::vec3(0.95f, 0.22f, 0.18f);
inline const glm::vec3 c_def_player_aabb_color        = glm::vec3(0.25f, 0.95f, 0.45f);
inline constexpr float c_def_frustum_alpha            = 0.18f;
inline const glm::vec3 c_def_frustum_color            = glm::vec3(0.22f, 0.55f, 1.00f);
inline const glm::vec3 c_def_camera_line_color        = glm::vec3(0.0f, 1.0f, 0.0f);
inline const glm::vec3 c_def_active_portal_color      = glm::vec3(0.20f, 0.40f, 1.00f);
inline const glm::vec3 c_def_portal_color             = glm::vec3(0.2f, 0.85f, 1.0f);
inline const glm::vec3 c_def_portal_tree_color        = glm::vec3(1.0f, 0.9f, 0.1f);
inline const glm::vec3 c_def_portal_look_color        = glm::vec3(1.0f, 0.35f, 0.85f);
inline const glm::vec3 c_def_portal_initial_color     = glm::vec3(0.55f, 0.25f, 0.85f);
inline const glm::vec3 c_def_portal_hover_color       = glm::vec3(0.15f, 0.95f, 0.28f);
inline const glm::vec3 c_def_portal_outline_color     = glm::vec3(0.20f, 0.45f, 1.00f);
inline constexpr float c_def_portal_outline_thickness = 2.0f;
inline constexpr int   c_def_portal_outline_unit      = 0; // 0 pixels, 1 points
inline constexpr bool  c_def_bloom_enabled            = true;
inline constexpr float c_def_bloom_intensity          = 1.15f;
inline constexpr float c_def_bloom_radius_px          = 8.0f;
inline const glm::vec3 c_def_active_edge_color        = glm::vec3(1.0f, 1.0f, 1.0f);
inline const glm::vec3 c_def_active_miss_color        = glm::vec3(1.00f, 0.55f, 0.15f);
inline const glm::vec3 c_def_active_miss_edge         = glm::vec3(1.00f, 0.70f, 0.20f);

inline glm::vec3       c_plane_color              = c_def_plane_color;
inline glm::vec3       c_face_color               = c_def_face_color;
inline glm::vec3       c_outline_color            = c_def_outline_color;
inline glm::vec3       c_solid_cell_color         = c_def_solid_cell_color;
inline glm::vec3       c_player_aabb_color        = c_def_player_aabb_color;
inline glm::vec3       c_frustum_color            = c_def_frustum_color;
inline glm::vec3       c_camera_line_color        = c_def_camera_line_color;
inline glm::vec3       c_active_portal_color      = c_def_active_portal_color;
inline glm::vec3       c_portal_color             = c_def_portal_color;
inline glm::vec3       c_portal_tree_color        = c_def_portal_tree_color;
inline glm::vec3       c_portal_look_color        = c_def_portal_look_color;
inline glm::vec3       c_portal_initial_color     = c_def_portal_initial_color;
inline glm::vec3       c_portal_hover_color       = c_def_portal_hover_color;
inline glm::vec3       c_portal_outline_color     = c_def_portal_outline_color;
inline float           c_portal_outline_thickness = c_def_portal_outline_thickness;
inline int             c_portal_outline_unit      = c_def_portal_outline_unit;
inline bool            c_bloom_enabled            = c_def_bloom_enabled;
inline float           c_bloom_intensity          = c_def_bloom_intensity;
inline float           c_bloom_radius_px          = c_def_bloom_radius_px;
inline glm::vec3       c_active_edge_color        = c_def_active_edge_color;
inline glm::vec3       c_active_miss_color        = c_def_active_miss_color;
inline glm::vec3       c_active_miss_edge         = c_def_active_miss_edge;
inline constexpr float c_face_lift_m              = 0.01f;

// Framebuffer pixels for the portal wire shader. unit 1 is typographic points.
inline float portal_outline_stroke_px(float content_scale)
{
  const float scale = content_scale < 1.0f ? 1.0f : content_scale;
  if (c_portal_outline_unit != 1)
    return c_portal_outline_thickness;

  return c_portal_outline_thickness * (96.0f / 72.0f) * scale;
}

} // namespace view

} // namespace qt
