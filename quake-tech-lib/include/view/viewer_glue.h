#pragma once

// Shared viewer helpers (collision AABB, slide move, mesh tint, viewer.ini prefs).
// Introduced in lesson 01 as part of quake-tech-lib; tutorials call these from tutNN.cpp glue.

#include <geom/aabb.h> // lesson 03
#include <geom/mesh.h>
#include <geom/polygon.h>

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
template <typename Tree>
std::vector<Convex_polygon> polygons_in_bsp_order(const Tree& tree, const std::vector<uint32_t>& order);

void append_mesh(Mesh& dst, const Mesh& src);

template <typename Tree>
void tint_bsp_node_highlight(const Tree& tree, const std::vector<uint32_t>& order, int32_t node,
                             std::vector<Convex_polygon>& shown);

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
  float     aux_frustum_alpha          = 0.18f;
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
  glm::vec3 color_plane                = glm::vec3(1.0f, 0.9f, 0.1f);
  glm::vec3 color_face                 = glm::vec3(1.0f, 0.35f, 0.85f);
  glm::vec3 color_outline              = glm::vec3(1.0f, 1.0f, 1.0f);
  glm::vec3 color_solid_cell           = glm::vec3(0.95f, 0.22f, 0.18f);
  glm::vec3 color_player_aabb          = glm::vec3(0.25f, 0.95f, 0.45f);
  glm::vec3 color_frustum              = glm::vec3(0.22f, 0.55f, 1.00f);
  glm::vec3 color_camera_line          = glm::vec3(0.0f, 1.0f, 0.0f);
  glm::vec3 color_active_portal        = glm::vec3(0.20f, 0.40f, 1.00f);
  glm::vec3 color_portal               = glm::vec3(0.2f, 0.85f, 1.0f);
  glm::vec3 color_portal_tree          = glm::vec3(1.0f, 0.9f, 0.1f);
  glm::vec3 color_portal_look          = glm::vec3(1.0f, 0.35f, 0.85f);
  glm::vec3 color_portal_initial       = glm::vec3(0.55f, 0.25f, 0.85f);
  glm::vec3 color_portal_outline       = glm::vec3(1.0f, 1.0f, 1.0f);
  glm::vec3 color_active_edge          = glm::vec3(1.0f, 1.0f, 1.0f);
  glm::vec3 color_active_miss          = glm::vec3(1.00f, 0.55f, 0.15f);
  glm::vec3 color_active_miss_edge     = glm::vec3(1.00f, 0.70f, 0.20f);
};

#ifndef __EMSCRIPTEN__
bool load_viewer_prefs(const std::filesystem::path& path, Viewer_prefs& prefs);
bool save_viewer_prefs(const std::filesystem::path& path, const Viewer_prefs& prefs);
#endif

} // namespace view

} // namespace qt

#include "viewer_glue.inl"
