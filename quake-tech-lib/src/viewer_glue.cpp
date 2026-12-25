// Viewer glue shared by tutorial mains and quake-tech.

#include <view/viewer_glue.h>

#include <bsp/compile_node.h>
#include <bsp/leaf_tree.h>
#include <bsp/query.h>
#include <bsp/query_leaf.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace view
{

void player_standing_aabb(const glm::vec3& eye, glm::vec3& center, glm::vec3& half)
{
  center   = eye;
  center.z = eye.z + 0.5f * (Player_body::player_above_eye_m - Player_body::player_below_eye_m);
  half     = glm::vec3(Player_body::camera_radius_m, Player_body::camera_radius_m,
                       0.5f * (Player_body::player_below_eye_m + Player_body::player_above_eye_m));
}

std::vector<Convex_polygon> polygons_in_bsp_order(const Bsp_tree& tree, const std::vector<uint32_t>& order)
{
  std::vector<Convex_polygon> out;
  out.reserve(order.size());
  for (uint32_t index : order)
    out.push_back(tree.polygons[index]);
  return out;
}

void append_mesh(Mesh& dst, const Mesh& src)
{
  const uint32_t base = static_cast<uint32_t>(dst.vertices.size());
  dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
  for (uint32_t index : src.triangle_indices)
    dst.triangle_indices.push_back(base + index);
  for (uint32_t index : src.edge_indices)
    dst.edge_indices.push_back(base + index);
}

void tint_bsp_node_highlight(const Bsp_tree& tree, const std::vector<uint32_t>& order, int32_t node,
                             std::vector<Convex_polygon>& shown)
{
  const std::vector<int32_t> owners  = bsp_polygon_owners(tree);
  const std::vector<uint8_t> subtree = bsp_subtree_nodes(tree, node);
  for (size_t i = 0; i < order.size() && i < shown.size(); ++i)
    if (const int32_t owner = owners[order[i]]; owner == node)
      shown[i].color = glm::mix(shown[i].color, glm::vec3(1.0f, 0.9f, 0.1f), 0.85f);
    else if (owner >= 0 && subtree[static_cast<size_t>(owner)])
      shown[i].color = glm::mix(shown[i].color, glm::vec3(0.2f, 0.85f, 1.0f), 0.45f);
}

namespace
{

template<typename Tree>
glm::vec3 slide_move_solid_impl(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius)
{
  constexpr float c_slide_step_m = 0.10f;
  glm::vec3       position       = from;
  for (int axis = 0; axis < 3; ++axis)
    if (const float delta = wanted[axis] - from[axis]; delta != 0.0f)
    {
      const int   steps = std::max(1, static_cast<int>(std::ceil(std::fabs(delta) / c_slide_step_m)));
      const float step  = delta / static_cast<float>(steps);
      for (int i = 0; i < steps; ++i)
      {
        glm::vec3 next = position;
        next[axis] += step;
        glm::vec3 center;
        glm::vec3 half;
        player_standing_aabb(next, center, half);
        half.x = radius;
        half.y = radius;
        if (bsp_aabb_overlaps_solid(tree, center - half, center + half))
          break;
        else
          position = next;
      }
    }
  return position;
}

} // namespace

glm::vec3 slide_move_solid(const Bsp_tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius)
{
  return slide_move_solid_impl(tree, from, wanted, radius);
}

glm::vec3 slide_move_solid(const Bsp_leaf_tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius)
{
  return slide_move_solid_impl(tree, from, wanted, radius);
}

#ifndef __EMSCRIPTEN__
bool load_viewer_prefs(const std::filesystem::path& path, Viewer_prefs& prefs)
{
  FILE* f = nullptr;
#if defined(_MSC_VER)
  if (fopen_s(&f, path.string().c_str(), "rb") != 0 || f == nullptr)
    return false;

#else
  f = std::fopen(path.string().c_str(), "rb");
  if (f == nullptr)
    return false;

#endif
  char line[256];
  while (std::fgets(line, static_cast<int>(sizeof(line)), f) != nullptr)
  {
    int   i = 0;
    float v = 0.0f;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    if (std::sscanf(line, "collide=%d", &i) == 1)
      prefs.collide = i != 0;
    else if (std::sscanf(line, "use_leaf_view=%d", &i) == 1)
      prefs.use_leaf_view = i != 0;
    else if (std::sscanf(line, "color_by_leaf=%d", &i) == 1)
      prefs.color_by_leaf = i != 0;
    else if (std::sscanf(line, "cull_portal_frustum=%d", &i) == 1)
      prefs.cull_portal_frustum = i != 0;
    else if (std::sscanf(line, "show_clipped_portals=%d", &i) == 1)
      prefs.show_clipped_portals = i != 0;
    else if (std::sscanf(line, "use_bsp_order=%d", &i) == 1)
      prefs.use_bsp_order = i != 0;
    else if (std::sscanf(line, "back_face_cull=%d", &i) == 1)
      prefs.back_face_cull = i != 0;
    else if (std::sscanf(line, "edges=%d", &i) == 1)
      prefs.edges = i != 0;
    else if (std::sscanf(line, "lighting=%d", &i) == 1)
      prefs.lighting = i != 0;
    else if (std::sscanf(line, "depth_test=%d", &i) == 1)
      prefs.depth_test = i != 0;
    else if (std::sscanf(line, "grid=%d", &i) == 1)
      prefs.grid = i != 0;
    else if (std::sscanf(line, "ssao=%d", &i) == 1)
      prefs.ssao = i != 0;
    else if (std::sscanf(line, "ssao_radius_m=%f", &v) == 1)
      prefs.ssao_radius_m = std::clamp(v, 0.10f, 2.50f);
    else if (std::sscanf(line, "ssao_bias_m=%f", &v) == 1)
      prefs.ssao_bias_m = std::clamp(v, 0.005f, 0.120f);
    else if (std::sscanf(line, "ssao_strength=%f", &v) == 1)
      prefs.ssao_strength = std::clamp(v, 0.0f, 1.0f);
    else if (std::sscanf(line, "tree_open=%d", &i) == 1)
      prefs.tree_open = i != 0;
    else if (std::sscanf(line, "aux_open=%d", &i) == 1)
      prefs.aux_open = i != 0;
    else if (std::sscanf(line, "aux_show_frustum=%d", &i) == 1)
      prefs.aux_show_frustum = i != 0;
    else if (std::sscanf(line, "aux_show_frustum_wireframe=%d", &i) == 1)
      prefs.aux_show_frustum_wireframe = i != 0;
    else if (std::sscanf(line, "aux_show_frustum_fill=%d", &i) == 1)
      prefs.aux_show_frustum_fill = i != 0;
    else if (std::sscanf(line, "aux_frustum_alpha=%f", &v) == 1)
      prefs.aux_frustum_alpha = std::clamp(v, 0.02f, 1.00f);
    else if (std::sscanf(line, "aux_follow_player=%d", &i) == 1)
      prefs.aux_follow_player = i != 0;
    else if (std::sscanf(line, "aux_back_face_cull=%d", &i) == 1)
      prefs.aux_back_face_cull = i != 0;
    else if (std::sscanf(line, "aux_show_active_portals=%d", &i) == 1)
      prefs.aux_show_active_portals = i != 0;
    else if (std::sscanf(line, "aux_portal_edge_px=%f", &v) == 1)
      prefs.aux_portal_edge_px = v;
    else if (std::sscanf(line, "aux_show_hidden_leaves=%d", &i) == 1)
      prefs.aux_show_hidden_leaves = i != 0;
    else if (std::sscanf(line, "aux_hidden_leaf_alpha=%f", &v) == 1)
      prefs.aux_hidden_leaf_alpha = std::clamp(v, 0.05f, 0.85f);
    else if (std::sscanf(line, "aux_hidden_leaf_color=%f,%f,%f", &r, &g, &b) == 3)
      prefs.aux_hidden_leaf_color = glm::vec3(r, g, b);
    else if (std::sscanf(line, "aux_show_hidden_leaf_outlines=%d", &i) == 1)
      prefs.aux_show_hidden_leaf_outlines = i != 0;
    else if (std::sscanf(line, "aux_hidden_leaf_outline_color=%f,%f,%f", &r, &g, &b) == 3)
      prefs.aux_hidden_leaf_outline_color = glm::vec3(r, g, b);
    else if (std::sscanf(line, "aux_hidden_leaf_outline_px=%f", &v) == 1)
      prefs.aux_hidden_leaf_outline_px = std::clamp(v, 0.5f, 8.0f);
    else if (std::sscanf(line, "annotate_solid_faces=%d", &i) == 1)
      prefs.annotate_solid_faces = i != 0;
    else if (std::sscanf(line, "annotate_solid_cell=%d", &i) == 1)
      prefs.annotate_solid_cell = i != 0;
    else if (std::sscanf(line, "light_radius_m=%f", &v) == 1)
      prefs.light_radius_m = v;
    else if (std::sscanf(line, "light_intensity=%f", &v) == 1)
      prefs.light_intensity = v;
    else if (std::sscanf(line, "ambient=%f", &v) == 1)
      prefs.ambient = v;
    else if (std::sscanf(line, "grid_spacing_m=%f", &v) == 1)
      prefs.grid_spacing_m = v;
    else if (std::sscanf(line, "move_speed_mps=%f", &v) == 1)
      prefs.move_speed_mps = v;
    else if (std::sscanf(line, "clear_r=%f", &v) == 1)
      prefs.clear_r = v;
    else if (std::sscanf(line, "clear_g=%f", &v) == 1)
      prefs.clear_g = v;
    else if (std::sscanf(line, "clear_b=%f", &v) == 1)
      prefs.clear_b = v;
    else if (std::sscanf(line, "colors_open=%d", &i) == 1)
      prefs.colors_open = i != 0;
    else if (std::sscanf(line, "color_plane=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_plane = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_face=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_face = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_outline=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_outline = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_solid_cell=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_solid_cell = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_player_aabb=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_player_aabb = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_frustum=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_frustum = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_camera_line=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_camera_line = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_active_portal=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_active_portal = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_portal=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_portal = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_portal_tree=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_portal_tree = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_portal_look=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_portal_look = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_portal_initial=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_portal_initial = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_portal_outline=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_portal_outline = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_active_edge=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_active_edge = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_active_miss=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_active_miss = glm::vec3(r, g, b);
    else if (std::sscanf(line, "color_active_miss_edge=%f,%f,%f", &r, &g, &b) == 3)
      prefs.color_active_miss_edge = glm::vec3(r, g, b);
  }
  std::fclose(f);
  return true;
}

bool save_viewer_prefs(const std::filesystem::path& path, const Viewer_prefs& prefs)
{
  FILE* f = nullptr;
#if defined(_MSC_VER)
  if (fopen_s(&f, path.string().c_str(), "wb") != 0 || f == nullptr)
    return false;

#else
  f = std::fopen(path.string().c_str(), "wb");
  if (f == nullptr)
    return false;

#endif
  std::fprintf(f, "collide=%d\n", prefs.collide ? 1 : 0);
  std::fprintf(f, "use_leaf_view=%d\n", prefs.use_leaf_view ? 1 : 0);
  std::fprintf(f, "color_by_leaf=%d\n", prefs.color_by_leaf ? 1 : 0);
  std::fprintf(f, "cull_portal_frustum=%d\n", prefs.cull_portal_frustum ? 1 : 0);
  std::fprintf(f, "show_clipped_portals=%d\n", prefs.show_clipped_portals ? 1 : 0);
  std::fprintf(f, "use_bsp_order=%d\n", prefs.use_bsp_order ? 1 : 0);
  std::fprintf(f, "back_face_cull=%d\n", prefs.back_face_cull ? 1 : 0);
  std::fprintf(f, "edges=%d\n", prefs.edges ? 1 : 0);
  std::fprintf(f, "lighting=%d\n", prefs.lighting ? 1 : 0);
  std::fprintf(f, "depth_test=%d\n", prefs.depth_test ? 1 : 0);
  std::fprintf(f, "grid=%d\n", prefs.grid ? 1 : 0);
  std::fprintf(f, "ssao=%d\n", prefs.ssao ? 1 : 0);
  std::fprintf(f, "ssao_radius_m=%.6f\n", prefs.ssao_radius_m);
  std::fprintf(f, "ssao_bias_m=%.6f\n", prefs.ssao_bias_m);
  std::fprintf(f, "ssao_strength=%.6f\n", prefs.ssao_strength);
  std::fprintf(f, "tree_open=%d\n", prefs.tree_open ? 1 : 0);
  std::fprintf(f, "aux_open=%d\n", prefs.aux_open ? 1 : 0);
  std::fprintf(f, "aux_show_frustum=%d\n", prefs.aux_show_frustum ? 1 : 0);
  std::fprintf(f, "aux_show_frustum_wireframe=%d\n", prefs.aux_show_frustum_wireframe ? 1 : 0);
  std::fprintf(f, "aux_show_frustum_fill=%d\n", prefs.aux_show_frustum_fill ? 1 : 0);
  std::fprintf(f, "aux_frustum_alpha=%.6f\n", prefs.aux_frustum_alpha);
  std::fprintf(f, "aux_follow_player=%d\n", prefs.aux_follow_player ? 1 : 0);
  std::fprintf(f, "aux_back_face_cull=%d\n", prefs.aux_back_face_cull ? 1 : 0);
  std::fprintf(f, "aux_show_active_portals=%d\n", prefs.aux_show_active_portals ? 1 : 0);
  std::fprintf(f, "aux_portal_edge_px=%.6f\n", prefs.aux_portal_edge_px);
  std::fprintf(f, "aux_show_hidden_leaves=%d\n", prefs.aux_show_hidden_leaves ? 1 : 0);
  std::fprintf(f, "aux_hidden_leaf_alpha=%.6f\n", prefs.aux_hidden_leaf_alpha);
  std::fprintf(f, "aux_hidden_leaf_color=%.6f,%.6f,%.6f\n", prefs.aux_hidden_leaf_color.x, prefs.aux_hidden_leaf_color.y,
               prefs.aux_hidden_leaf_color.z);
  std::fprintf(f, "aux_show_hidden_leaf_outlines=%d\n", prefs.aux_show_hidden_leaf_outlines ? 1 : 0);
  std::fprintf(f, "aux_hidden_leaf_outline_color=%.6f,%.6f,%.6f\n", prefs.aux_hidden_leaf_outline_color.x,
               prefs.aux_hidden_leaf_outline_color.y, prefs.aux_hidden_leaf_outline_color.z);
  std::fprintf(f, "aux_hidden_leaf_outline_px=%.6f\n", prefs.aux_hidden_leaf_outline_px);
  std::fprintf(f, "annotate_solid_faces=%d\n", prefs.annotate_solid_faces ? 1 : 0);
  std::fprintf(f, "annotate_solid_cell=%d\n", prefs.annotate_solid_cell ? 1 : 0);
  std::fprintf(f, "light_radius_m=%.6f\n", prefs.light_radius_m);
  std::fprintf(f, "light_intensity=%.6f\n", prefs.light_intensity);
  std::fprintf(f, "ambient=%.6f\n", prefs.ambient);
  std::fprintf(f, "grid_spacing_m=%.6f\n", prefs.grid_spacing_m);
  std::fprintf(f, "move_speed_mps=%.6f\n", prefs.move_speed_mps);
  std::fprintf(f, "clear_r=%.6f\n", prefs.clear_r);
  std::fprintf(f, "clear_g=%.6f\n", prefs.clear_g);
  std::fprintf(f, "clear_b=%.6f\n", prefs.clear_b);
  std::fprintf(f, "colors_open=%d\n", prefs.colors_open ? 1 : 0);
  std::fprintf(f, "color_plane=%.6f,%.6f,%.6f\n", prefs.color_plane.x, prefs.color_plane.y, prefs.color_plane.z);
  std::fprintf(f, "color_face=%.6f,%.6f,%.6f\n", prefs.color_face.x, prefs.color_face.y, prefs.color_face.z);
  std::fprintf(f, "color_outline=%.6f,%.6f,%.6f\n", prefs.color_outline.x, prefs.color_outline.y, prefs.color_outline.z);
  std::fprintf(f, "color_solid_cell=%.6f,%.6f,%.6f\n", prefs.color_solid_cell.x, prefs.color_solid_cell.y,
               prefs.color_solid_cell.z);
  std::fprintf(f, "color_player_aabb=%.6f,%.6f,%.6f\n", prefs.color_player_aabb.x, prefs.color_player_aabb.y,
               prefs.color_player_aabb.z);
  std::fprintf(f, "color_frustum=%.6f,%.6f,%.6f\n", prefs.color_frustum.x, prefs.color_frustum.y, prefs.color_frustum.z);
  std::fprintf(f, "color_camera_line=%.6f,%.6f,%.6f\n", prefs.color_camera_line.x, prefs.color_camera_line.y,
               prefs.color_camera_line.z);
  std::fprintf(f, "color_active_portal=%.6f,%.6f,%.6f\n", prefs.color_active_portal.x, prefs.color_active_portal.y,
               prefs.color_active_portal.z);
  std::fprintf(f, "color_portal=%.6f,%.6f,%.6f\n", prefs.color_portal.x, prefs.color_portal.y, prefs.color_portal.z);
  std::fprintf(f, "color_portal_tree=%.6f,%.6f,%.6f\n", prefs.color_portal_tree.x, prefs.color_portal_tree.y,
               prefs.color_portal_tree.z);
  std::fprintf(f, "color_portal_look=%.6f,%.6f,%.6f\n", prefs.color_portal_look.x, prefs.color_portal_look.y,
               prefs.color_portal_look.z);
  std::fprintf(f, "color_portal_initial=%.6f,%.6f,%.6f\n", prefs.color_portal_initial.x, prefs.color_portal_initial.y,
               prefs.color_portal_initial.z);
  std::fprintf(f, "color_portal_outline=%.6f,%.6f,%.6f\n", prefs.color_portal_outline.x, prefs.color_portal_outline.y,
               prefs.color_portal_outline.z);
  std::fprintf(f, "color_active_edge=%.6f,%.6f,%.6f\n", prefs.color_active_edge.x, prefs.color_active_edge.y,
               prefs.color_active_edge.z);
  std::fprintf(f, "color_active_miss=%.6f,%.6f,%.6f\n", prefs.color_active_miss.x, prefs.color_active_miss.y,
               prefs.color_active_miss.z);
  std::fprintf(f, "color_active_miss_edge=%.6f,%.6f,%.6f\n", prefs.color_active_miss_edge.x, prefs.color_active_miss_edge.y,
               prefs.color_active_miss_edge.z);
  std::fclose(f);
  return true;
}
#endif

} // namespace view
