#pragma once

// Shared viewer helpers (collision AABB, slide move, node highlight state, per-exe .ini prefs).
// Introduced in lesson 01 as part of quake-tech-lib; tutorials call these from tutNN.cpp glue.

#include <geom/aabb.h> // lesson 03
#include <geom/mesh.h>
#include <geom/polygon.h>
#include <view/annotation_colors.h>
#include <view/viewer_prefs.h>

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
template <typename Tree> void fill_bsp_node_highlight(const Tree& tree, int32_t node, std::vector<uint8_t>& highlight);

void append_mesh(Mesh& dst, const Mesh& src);

// Slide `from` toward `wanted` without entering solid. If the standing box already overlaps
// (Earth can leave the camera there), move it to a nearby free pose first, preferring a lift.
template <typename Tree>
glm::vec3 slide_move_solid(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius);

// Live objects the panels and renderer already use. Null color pointers are left alone.
struct Viewer_colors
{
  glm::vec3* plane                    = nullptr;
  glm::vec3* face                     = nullptr;
  glm::vec3* outline                  = nullptr;
  glm::vec3* solid_cell               = nullptr;
  glm::vec3* player_aabb              = nullptr;
  glm::vec3* frustum                  = nullptr;
  glm::vec3* camera_line              = nullptr;
  glm::vec3* active_portal            = nullptr;
  glm::vec3* portal                   = nullptr;
  glm::vec3* portal_tree              = nullptr;
  glm::vec3* portal_look              = nullptr;
  glm::vec3* portal_initial           = nullptr;
  glm::vec3* portal_hover             = nullptr;
  glm::vec3* portal_outline           = nullptr;
  float*     portal_outline_thickness = nullptr;
  int*       portal_outline_unit      = nullptr;
  glm::vec3* active_edge              = nullptr;
  glm::vec3* active_miss              = nullptr;
  glm::vec3* active_miss_edge         = nullptr;
  bool*      bloom_enabled            = nullptr;
  float*     bloom_intensity          = nullptr;
  float*     bloom_radius_px          = nullptr;
};

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux> struct Viewer_live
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

// Lessons 04-05: geom colors, local frustum color, highlight glow.
Viewer_colors viewer_colors_bsp(glm::vec3& frustum);

// Lesson 06: portal wires use a local edge color.
Viewer_colors viewer_colors_portal_gen(glm::vec3& frustum, glm::vec3& portal_outline);

// Lessons 07-09: clipped portal colors and a local frustum color.
Viewer_colors viewer_colors_portal_clip(glm::vec3& frustum);

// Lesson 10+ and the application: walk colors, including the library frustum color.
Viewer_colors viewer_colors_walk();

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
Viewer_live<Draw_options, Camera, Tree_view, Aux> viewer_live(Draw_options& draw_opts, Camera& camera, glm::vec4& clear_color,
                                                              Tree_view& tree_view, Aux& aux_view, bool& colors_open,
                                                              bool& ssao, float& ssao_radius_m, float& ssao_bias_m,
                                                              float& ssao_strength, Viewer_colors colors);

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
void apply_viewer_prefs(const Viewer_prefs& prefs, Viewer_live<Draw_options, Camera, Tree_view, Aux>& live);

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
void capture_viewer_prefs(Viewer_prefs& prefs, const Viewer_live<Draw_options, Camera, Tree_view, Aux>& live);

#ifndef __EMSCRIPTEN__
// Native settings file next to the exe: `<exe-stem>.ini` (`tut04_bsp_node_compiler.ini`, `quake-tech.ini`).
std::filesystem::path viewer_prefs_ini_path(int argc, char** argv);
bool                  load_viewer_prefs(const std::filesystem::path& path, Viewer_prefs& prefs);
bool                  save_viewer_prefs(const std::filesystem::path& path, const Viewer_prefs& prefs);
#endif

} // namespace view

} // namespace qt

#include "viewer_glue.inl"
