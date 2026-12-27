#pragma once

// Default viewer/render prefs (`<exe-stem>.ini` in lesson 04+). Early lessons include this only.

#include <view/annotation_colors.h>

#include <glm/glm.hpp>

namespace qt
{

namespace view
{

struct Viewer_prefs
{
  bool      collide                       = true;
  bool      use_leaf_view                 = true;
  bool      color_by_leaf                 = true;
  bool      cull_portal_frustum           = false;
  bool      show_clipped_portals          = true;
  bool      use_bsp_order                 = true;
  bool      back_face_cull                = true;
  bool      edges                         = false;
  bool      lighting                      = true;
  bool      depth_test                    = true;
  bool      grid                          = true;
  bool      ssao                          = true;
  float     ssao_radius_m                 = 0.55f;
  float     ssao_bias_m                   = 0.03f;
  float     ssao_strength                 = 0.85f;
  bool      tree_open                     = true;
  bool      aux_open                      = true;
  bool      aux_show_frustum              = true;
  bool      aux_show_frustum_wireframe    = true;
  bool      aux_show_frustum_fill         = true;
  float     aux_frustum_alpha             = c_def_frustum_alpha;
  bool      aux_follow_player             = true;
  bool      aux_back_face_cull            = true;
  bool      aux_show_active_portals       = true;
  float     aux_portal_edge_px            = 2.5f;
  bool      aux_show_hidden_leaves        = false;
  float     aux_hidden_leaf_alpha         = 0.35f;
  glm::vec3 aux_hidden_leaf_color         = glm::vec3(0.25f, 0.45f, 0.95f);
  bool      aux_show_hidden_leaf_outlines = false;
  glm::vec3 aux_hidden_leaf_outline_color = glm::vec3(0.70f, 0.88f, 1.00f);
  float     aux_hidden_leaf_outline_px    = 2.0f;
  bool      annotate_solid_faces          = true;
  bool      annotate_solid_cell           = true;
  float     light_radius_m                = 12.0f;
  float     light_intensity               = 1.2f;
  float     ambient                       = 0.2f;
  float     grid_spacing_m                = 1.0f;
  float     move_speed_mps                = 15.0f;
  float     clear_r                       = 0.12f;
  float     clear_g                       = 0.14f;
  float     clear_b                       = 0.18f;
  bool      colors_open                   = false;
  bool      node_bsp_open                 = true;
  bool      leaf_bsp_open                 = true;
  bool      csg_open                      = true;
  bool      portals_pvs_open              = true;
  glm::vec3 color_plane                   = c_def_plane_color;
  glm::vec3 color_face                    = c_def_face_color;
  glm::vec3 color_outline                 = c_def_outline_color;
  glm::vec3 color_solid_cell              = c_def_solid_cell_color;
  glm::vec3 color_player_aabb             = c_def_player_aabb_color;
  glm::vec3 color_frustum                 = c_def_frustum_color;
  glm::vec3 color_camera_line             = c_def_camera_line_color;
  glm::vec3 color_active_portal           = c_def_active_portal_color;
  glm::vec3 color_portal                  = c_def_portal_color;
  glm::vec3 color_portal_tree             = c_def_portal_tree_color;
  glm::vec3 color_portal_look             = c_def_portal_look_color;
  glm::vec3 color_portal_initial          = c_def_portal_initial_color;
  glm::vec3 color_portal_hover            = c_def_portal_hover_color;
  glm::vec3 color_portal_outline          = c_def_portal_outline_color;
  float     portal_outline_thickness      = c_def_portal_outline_thickness;
  int       portal_outline_unit           = c_def_portal_outline_unit;
  glm::vec3 color_active_edge             = c_def_active_edge_color;
  glm::vec3 color_active_miss             = c_def_active_miss_color;
  glm::vec3 color_active_miss_edge        = c_def_active_miss_edge;
  bool      bloom_enabled                 = c_def_bloom_enabled;
  float     bloom_intensity               = c_def_bloom_intensity;
  float     bloom_radius_px               = c_def_bloom_radius_px;
};

} // namespace view

} // namespace qt