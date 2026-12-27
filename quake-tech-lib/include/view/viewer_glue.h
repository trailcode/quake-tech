#pragma once

// Shared viewer helpers (collision AABB, slide move, node highlight state, viewer.ini prefs).
// Introduced in lesson 01 as part of quake-tech-lib; tutorials call these from tutNN.cpp glue.

#include <geom/aabb.h> // lesson 03
#include <geom/mesh.h>
#include <geom/polygon.h>
#include <view/annotation_colors.h>

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace qt
{

namespace view
{

// Player body: 5 ft 9 in tall, eyes 4.5 in below the top. XY half-width matches wall probe.
struct Player_body
{
  static constexpr float camera_radius_m    = 0.25f;
  static constexpr float player_below_eye_m = 1.6383f;
  static constexpr float player_above_eye_m = 0.1143f;
};

Aabb player_standing_aabb(const glm::vec3& eye);

// Tree is the lesson-local or library BSP type: same fields, possibly a different C++ type. Query
// helpers are found by ADL on Tree.
// One highlight byte per tree polygon: node faces, subtree faces, or none. `build_mesh` reads it by polygon index.
template <typename Tree>
void fill_bsp_node_highlight(const Tree& tree, int32_t node, std::vector<uint8_t>& highlight);

void append_mesh(Mesh& dst, const Mesh& src);

template <typename Tree>
glm::vec3 slide_move_solid(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius);

struct Viewer_prefs
{
  bool      collide                    = true;
  bool      use_leaf_view              = true;
  bool      color_by_leaf              = true;
  bool      cull_portal_frustum        = false;
  bool      show_clipped_portals       = true;
  bool      use_bsp_order              = true;
  bool      back_face_cull             = true;
  bool      edges                      = false;
  bool      lighting                   = true;
  bool      depth_test                 = true;
  bool      grid                       = true;
  bool      ssao                       = true;
  float     ssao_radius_m              = 0.55f;
  float     ssao_bias_m                = 0.03f;
  float     ssao_strength              = 0.85f;
  bool      tree_open                  = true;
  bool      aux_open                   = true;
  bool      aux_show_frustum           = true;
  bool      aux_show_frustum_wireframe = true;
  bool      aux_show_frustum_fill      = true;
  float     aux_frustum_alpha          = c_def_frustum_alpha;
  bool      aux_follow_player          = true;
  bool      aux_back_face_cull         = true;
  bool      aux_show_active_portals    = true;
  float     aux_portal_edge_px         = 2.5f;
  bool      aux_show_hidden_leaves     = false;
  float     aux_hidden_leaf_alpha      = 0.35f;
  glm::vec3 aux_hidden_leaf_color      = glm::vec3(0.25f, 0.45f, 0.95f);
  bool      aux_show_hidden_leaf_outlines = false;
  glm::vec3 aux_hidden_leaf_outline_color = glm::vec3(0.70f, 0.88f, 1.00f);
  float     aux_hidden_leaf_outline_px    = 2.0f;
  bool      annotate_solid_faces       = true;
  bool      annotate_solid_cell        = true;
  float     light_radius_m             = 12.0f;
  float     light_intensity            = 1.2f;
  float     ambient                    = 0.2f;
  float     grid_spacing_m             = 1.0f;
  float     move_speed_mps             = 15.0f;
  float     clear_r                    = 0.12f;
  float     clear_g                    = 0.14f;
  float     clear_b                    = 0.18f;
  bool      colors_open                = false;
  glm::vec3 color_plane                = c_def_plane_color;
  glm::vec3 color_face                 = c_def_face_color;
  glm::vec3 color_outline              = c_def_outline_color;
  glm::vec3 color_solid_cell           = c_def_solid_cell_color;
  glm::vec3 color_player_aabb          = c_def_player_aabb_color;
  glm::vec3 color_frustum              = c_def_frustum_color;
  glm::vec3 color_camera_line          = c_def_camera_line_color;
  glm::vec3 color_active_portal        = c_def_active_portal_color;
  glm::vec3 color_portal               = c_def_portal_color;
  glm::vec3 color_portal_tree          = c_def_portal_tree_color;
  glm::vec3 color_portal_look          = c_def_portal_look_color;
  glm::vec3 color_portal_initial       = c_def_portal_initial_color;
  glm::vec3 color_portal_hover         = c_def_portal_hover_color;
  glm::vec3 color_portal_outline     = c_def_portal_outline_color;
  float     portal_outline_thickness = c_def_portal_outline_thickness;
  int       portal_outline_unit      = c_def_portal_outline_unit;
  glm::vec3 color_active_edge        = c_def_active_edge_color;
  glm::vec3 color_active_miss          = c_def_active_miss_color;
  glm::vec3 color_active_miss_edge     = c_def_active_miss_edge;
  bool      bloom_enabled              = c_def_bloom_enabled;
  float     bloom_intensity            = c_def_bloom_intensity;
  float     bloom_radius_px            = c_def_bloom_radius_px;
};

// Live objects the panels and renderer already use. Null color pointers are left alone.
struct Viewer_colors
{
  glm::vec3* plane                     = nullptr;
  glm::vec3* face                      = nullptr;
  glm::vec3* outline                   = nullptr;
  glm::vec3* solid_cell                = nullptr;
  glm::vec3* player_aabb               = nullptr;
  glm::vec3* frustum                   = nullptr;
  glm::vec3* camera_line               = nullptr;
  glm::vec3* active_portal             = nullptr;
  glm::vec3* portal                    = nullptr;
  glm::vec3* portal_tree               = nullptr;
  glm::vec3* portal_look               = nullptr;
  glm::vec3* portal_initial            = nullptr;
  glm::vec3* portal_hover              = nullptr;
  glm::vec3* portal_outline            = nullptr;
  float*     portal_outline_thickness  = nullptr;
  int*       portal_outline_unit       = nullptr;
  glm::vec3* active_edge               = nullptr;
  glm::vec3* active_miss               = nullptr;
  glm::vec3* active_miss_edge          = nullptr;
  bool*      bloom_enabled             = nullptr;
  float*     bloom_intensity           = nullptr;
  float*     bloom_radius_px           = nullptr;
};

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
struct Viewer_live
{
  Draw_options& draw_opts;
  Camera&       camera;
  glm::vec4&    clear_color;
  Tree_view&    tree_view;
  Aux&          aux_view;
  bool&         colors_open;
  bool&         ssao;
  float&        ssao_radius_m;
  float&        ssao_bias_m;
  float&        ssao_strength;
  Viewer_colors colors;
};

// Lessons 04-06: geom colors, local frustum color, highlight glow.
Viewer_colors viewer_colors_bsp(glm::vec3& frustum);

// Lesson 07: portal wires use a local edge color.
Viewer_colors viewer_colors_portal_gen(glm::vec3& frustum, glm::vec3& portal_outline);

// Lessons 08-10: clipped portal colors and a local frustum color.
Viewer_colors viewer_colors_portal_clip(glm::vec3& frustum);

// Lesson 11+ and the application: walk colors, including the library frustum color.
Viewer_colors viewer_colors_walk();

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
Viewer_live<Draw_options, Camera, Tree_view, Aux> viewer_live(Draw_options& draw_opts, Camera& camera,
                                                             glm::vec4& clear_color, Tree_view& tree_view, Aux& aux_view,
                                                             bool& colors_open, bool& ssao, float& ssao_radius_m,
                                                             float& ssao_bias_m, float& ssao_strength,
                                                             Viewer_colors colors);

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
void apply_viewer_prefs(const Viewer_prefs& prefs, Viewer_live<Draw_options, Camera, Tree_view, Aux>& live);

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
void capture_viewer_prefs(Viewer_prefs& prefs, const Viewer_live<Draw_options, Camera, Tree_view, Aux>& live);

#ifndef __EMSCRIPTEN__
bool load_viewer_prefs(const std::filesystem::path& path, Viewer_prefs& prefs);
bool save_viewer_prefs(const std::filesystem::path& path, const Viewer_prefs& prefs);
#endif

} // namespace view

} // namespace qt

#include "viewer_glue.inl"
