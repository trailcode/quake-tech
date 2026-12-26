#pragma once

// Highlight colors, and how far overlays sit off coplanar geometry so they do not fight it for depth.
// Shared by the application and tutorials from lesson 04. Lessons 04-10 still use a green frustum
// default and alpha 0.12 in tutNN.cpp. Portal wires default to green and stay editable in Annotation colors.

#include <glm/glm.hpp>

namespace qt
{

namespace view
{

inline const glm::vec3 c_def_plane_color          = glm::vec3(1.0f, 0.9f, 0.1f);
inline const glm::vec3 c_def_face_color           = glm::vec3(1.0f, 0.35f, 0.85f);
inline const glm::vec3 c_def_outline_color        = glm::vec3(1.0f, 1.0f, 1.0f);
inline const glm::vec3 c_def_solid_cell_color     = glm::vec3(0.95f, 0.22f, 0.18f);
inline const glm::vec3 c_def_player_aabb_color    = glm::vec3(0.25f, 0.95f, 0.45f);
inline constexpr float c_def_frustum_alpha        = 0.18f;
inline const glm::vec3 c_def_frustum_color        = glm::vec3(0.22f, 0.55f, 1.00f);
inline const glm::vec3 c_def_camera_line_color    = glm::vec3(0.0f, 1.0f, 0.0f);
inline const glm::vec3 c_def_active_portal_color  = glm::vec3(0.20f, 0.40f, 1.00f);
inline const glm::vec3 c_def_portal_color         = glm::vec3(0.2f, 0.85f, 1.0f);
inline const glm::vec3 c_def_portal_tree_color    = glm::vec3(1.0f, 0.9f, 0.1f);
inline const glm::vec3 c_def_portal_look_color    = glm::vec3(1.0f, 0.35f, 0.85f);
inline const glm::vec3 c_def_portal_initial_color = glm::vec3(0.55f, 0.25f, 0.85f);
inline const glm::vec3 c_def_portal_outline_color = glm::vec3(0.15f, 0.95f, 0.28f);
inline const glm::vec3 c_def_active_edge_color    = glm::vec3(1.0f, 1.0f, 1.0f);
inline const glm::vec3 c_def_active_miss_color    = glm::vec3(1.00f, 0.55f, 0.15f);
inline const glm::vec3 c_def_active_miss_edge     = glm::vec3(1.00f, 0.70f, 0.20f);

inline glm::vec3       c_plane_color          = c_def_plane_color;
inline glm::vec3       c_face_color           = c_def_face_color;
inline glm::vec3       c_outline_color        = c_def_outline_color;
inline glm::vec3       c_solid_cell_color     = c_def_solid_cell_color;
inline glm::vec3       c_player_aabb_color    = c_def_player_aabb_color;
inline glm::vec3       c_frustum_color        = c_def_frustum_color;
inline glm::vec3       c_camera_line_color    = c_def_camera_line_color;
inline glm::vec3       c_active_portal_color  = c_def_active_portal_color;
inline glm::vec3       c_portal_color         = c_def_portal_color;
inline glm::vec3       c_portal_tree_color    = c_def_portal_tree_color;
inline glm::vec3       c_portal_look_color    = c_def_portal_look_color;
inline glm::vec3       c_portal_initial_color = c_def_portal_initial_color;
inline glm::vec3       c_portal_outline_color = c_def_portal_outline_color;
inline glm::vec3       c_active_edge_color    = c_def_active_edge_color;
inline glm::vec3       c_active_miss_color    = c_def_active_miss_color;
inline glm::vec3       c_active_miss_edge     = c_def_active_miss_edge;
inline constexpr float c_face_lift_m = 0.01f;

} // namespace view

} // namespace qt
