// Template implementations for viewer_glue.h (included only from that header).

#include <algorithm>
#include <cmath>

namespace qt
{

namespace view
{

using qt::c_mesh_highlight_node;
using qt::c_mesh_highlight_none;
using qt::c_mesh_highlight_subtree;

template <typename Tree> void fill_bsp_node_highlight(const Tree& tree, int32_t node, std::vector<uint8_t>& highlight)
{
  highlight.assign(tree.polygons.size(), c_mesh_highlight_none);
  if (node < 0)
    return;

  const std::vector<int32_t> owners  = bsp_polygon_owners(tree);
  const std::vector<uint8_t> subtree = bsp_subtree_nodes(tree, node);
  for (size_t i = 0; i < tree.polygons.size() && i < owners.size(); ++i)
    if (const int32_t owner = owners[i]; owner == node)
      highlight[i] = c_mesh_highlight_node;
    else if (owner >= 0 && static_cast<size_t>(owner) < subtree.size() && subtree[static_cast<size_t>(owner)])
      highlight[i] = c_mesh_highlight_subtree;
}

inline Aabb player_collision_aabb_(const glm::vec3& eye, float radius)
{
  const Aabb      standing = player_standing_aabb(eye);
  const glm::vec3 center   = standing.center();
  glm::vec3       half     = standing.half_extent();
  half.x                   = radius;
  half.y                   = radius;
  return aabb_from_center_half(center, half);
}

template <typename Tree> bool player_box_overlaps_solid_(const Tree& tree, const glm::vec3& eye, float radius)
{
  return bsp_aabb_overlaps_solid(tree, player_collision_aabb_(eye, radius));
}

template <typename Tree>
bool find_free_xy_(const Tree& tree, const glm::vec3& origin, float radius, float step_m, float reach_m, glm::vec3& out)
{
  const int rings = std::max(1, static_cast<int>(std::ceil(reach_m / step_m)));
  for (int ring = 1; ring <= rings; ++ring)
  {
    bool      found = false;
    float     best  = 0.0f;
    glm::vec3 pick  = origin;
    for (int ix = -ring; ix <= ring; ++ix)
      for (int iy = -ring; iy <= ring; ++iy)
      {
        if (std::max(std::abs(ix), std::abs(iy)) != ring)
          continue;

        glm::vec3 cand = origin;
        cand.x += step_m * static_cast<float>(ix);
        cand.y += step_m * static_cast<float>(iy);
        if (player_box_overlaps_solid_(tree, cand, radius))
          continue;

        const float dx = cand.x - origin.x;
        const float dy = cand.y - origin.y;
        const float d2 = dx * dx + dy * dy;
        if (!found || d2 < best)
        {
          found = true;
          best  = d2;
          pick  = cand;
        }
      }

    if (found)
    {
      out = pick;
      return true;
    }
  }
  return false;
}

template <typename Tree> glm::vec3 unstick_player_solid_(const Tree& tree, const glm::vec3& from, float radius)
{
  if (!player_box_overlaps_solid_(tree, from, radius))
    return from;

  constexpr float c_step_m     = 0.05f;
  constexpr float c_z_reach_m  = 3.0f;
  constexpr float c_xy_reach_m = 4.0f;
  const int       z_steps      = std::max(1, static_cast<int>(std::ceil(c_z_reach_m / c_step_m)));

  for (int i = 1; i <= z_steps; ++i)
  {
    glm::vec3 cand = from;
    cand.z += c_step_m * static_cast<float>(i);
    if (!player_box_overlaps_solid_(tree, cand, radius))
      return cand;
  }

  for (int i = 1; i <= z_steps; ++i)
  {
    glm::vec3 cand = from;
    cand.z -= c_step_m * static_cast<float>(i);
    if (!player_box_overlaps_solid_(tree, cand, radius))
      return cand;
  }

  glm::vec3 free_xy = from;
  if (find_free_xy_(tree, from, radius, c_step_m, c_xy_reach_m, free_xy))
    return free_xy;

  constexpr float c_combo_step_m  = 0.10f;
  constexpr float c_combo_reach_m = 2.5f;
  const int       combo_z         = std::max(1, static_cast<int>(std::ceil(c_z_reach_m / c_combo_step_m)));
  for (int sign = 1; sign >= -1; sign -= 2)
    for (int i = 1; i <= combo_z; ++i)
    {
      glm::vec3 origin = from;
      origin.z += static_cast<float>(sign) * c_combo_step_m * static_cast<float>(i);
      if (find_free_xy_(tree, origin, radius, c_combo_step_m, c_combo_reach_m, free_xy))
        return free_xy;
    }

  return from;
}

template <typename Tree>
glm::vec3 slide_move_solid(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius)
{
  constexpr float c_slide_step_m = 0.10f;
  glm::vec3       position       = unstick_player_solid_(tree, from, radius);
  for (int axis = 0; axis < 3; ++axis)
    if (const float delta = wanted[axis] - position[axis]; delta != 0.0f)
    {
      const int   steps = std::max(1, static_cast<int>(std::ceil(std::fabs(delta) / c_slide_step_m)));
      const float step  = delta / static_cast<float>(steps);
      for (int i = 0; i < steps; ++i)
      {
        glm::vec3 next = position;
        next[axis] += step;
        if (player_box_overlaps_solid_(tree, next, radius))
          break;

        position = next;
      }
    }
  return position;
}

inline void apply_color_(glm::vec3* dst, const glm::vec3& src)
{
  if (dst)
    *dst = src;
}

inline void capture_color_(glm::vec3& dst, const glm::vec3* src)
{
  if (src)
    dst = *src;
}

inline Viewer_colors viewer_colors_bsp(glm::vec3& frustum)
{
  Viewer_colors colors;
  colors.plane           = &c_plane_color;
  colors.face            = &c_face_color;
  colors.outline         = &c_outline_color;
  colors.solid_cell      = &c_solid_cell_color;
  colors.player_aabb     = &c_player_aabb_color;
  colors.frustum         = &frustum;
  colors.bloom_enabled   = &c_bloom_enabled;
  colors.bloom_intensity = &c_bloom_intensity;
  colors.bloom_radius_px = &c_bloom_radius_px;
  return colors;
}

inline Viewer_colors viewer_colors_portal_gen(glm::vec3& frustum, glm::vec3& portal_outline)
{
  Viewer_colors colors            = viewer_colors_bsp(frustum);
  colors.portal                   = &c_portal_color;
  colors.portal_tree              = &c_portal_tree_color;
  colors.portal_look              = &c_portal_look_color;
  colors.portal_hover             = &c_portal_hover_color;
  colors.portal_outline           = &portal_outline;
  colors.portal_outline_thickness = &c_portal_outline_thickness;
  colors.portal_outline_unit      = &c_portal_outline_unit;
  return colors;
}

inline Viewer_colors viewer_colors_portal_clip(glm::vec3& frustum)
{
  Viewer_colors colors  = viewer_colors_portal_gen(frustum, c_portal_outline_color);
  colors.portal_initial = &c_portal_initial_color;
  return colors;
}

inline Viewer_colors viewer_colors_walk()
{
  Viewer_colors colors    = viewer_colors_portal_clip(c_frustum_color);
  colors.camera_line      = &c_camera_line_color;
  colors.active_portal    = &c_active_portal_color;
  colors.active_edge      = &c_active_edge_color;
  colors.active_miss      = &c_active_miss_color;
  colors.active_miss_edge = &c_active_miss_edge;
  return colors;
}

template <typename Aux> void apply_hidden_leaf_prefs_(const Viewer_prefs& prefs, Aux& aux)
{
  if constexpr (requires { aux.show_hidden_leaves(); })
  {
    aux.show_hidden_leaves()        = prefs.aux_show_hidden_leaves;
    aux.hidden_leaf_alpha()         = prefs.aux_hidden_leaf_alpha;
    aux.hidden_leaf_color()         = prefs.aux_hidden_leaf_color;
    aux.show_hidden_leaf_outlines() = prefs.aux_show_hidden_leaf_outlines;
    aux.hidden_leaf_outline_color() = prefs.aux_hidden_leaf_outline_color;
    aux.hidden_leaf_outline_px()    = prefs.aux_hidden_leaf_outline_px;
  }
}

template <typename Aux> void apply_active_portal_prefs_(const Viewer_prefs& prefs, Aux& aux)
{
  if constexpr (requires { aux.show_active_portals(); })
  {
    aux.show_active_portals() = prefs.aux_show_active_portals;
    aux.portal_edge_px()      = prefs.aux_portal_edge_px;
  }
}

template <typename Aux> void apply_aux_prefs_(const Viewer_prefs& prefs, Aux& aux)
{
  aux.open()                   = prefs.aux_open;
  aux.show_frustum()           = prefs.aux_show_frustum;
  aux.show_frustum_wireframe() = prefs.aux_show_frustum_wireframe;
  aux.show_frustum_fill()      = prefs.aux_show_frustum_fill;
  aux.frustum_alpha()          = prefs.aux_frustum_alpha;
  aux.follow_player()          = prefs.aux_follow_player;
  aux.back_face_cull()         = prefs.aux_back_face_cull;
  apply_hidden_leaf_prefs_(prefs, aux);
  apply_active_portal_prefs_(prefs, aux);
}

template <typename Aux> void capture_hidden_leaf_prefs_(Viewer_prefs& prefs, const Aux& aux)
{
  if constexpr (requires { aux.show_hidden_leaves(); })
  {
    prefs.aux_show_hidden_leaves        = aux.show_hidden_leaves();
    prefs.aux_hidden_leaf_alpha         = aux.hidden_leaf_alpha();
    prefs.aux_hidden_leaf_color         = aux.hidden_leaf_color();
    prefs.aux_show_hidden_leaf_outlines = aux.show_hidden_leaf_outlines();
    prefs.aux_hidden_leaf_outline_color = aux.hidden_leaf_outline_color();
    prefs.aux_hidden_leaf_outline_px    = aux.hidden_leaf_outline_px();
  }
}

template <typename Aux> void capture_active_portal_prefs_(Viewer_prefs& prefs, const Aux& aux)
{
  if constexpr (requires { aux.show_active_portals(); })
  {
    prefs.aux_show_active_portals = aux.show_active_portals();
    prefs.aux_portal_edge_px      = aux.portal_edge_px();
  }
}

template <typename Aux> void capture_aux_prefs_(Viewer_prefs& prefs, const Aux& aux)
{
  prefs.aux_open                   = aux.open();
  prefs.aux_show_frustum           = aux.show_frustum();
  prefs.aux_show_frustum_wireframe = aux.show_frustum_wireframe();
  prefs.aux_show_frustum_fill      = aux.show_frustum_fill();
  prefs.aux_frustum_alpha          = aux.frustum_alpha();
  prefs.aux_follow_player          = aux.follow_player();
  prefs.aux_back_face_cull         = aux.back_face_cull();
  capture_hidden_leaf_prefs_(prefs, aux);
  capture_active_portal_prefs_(prefs, aux);
}

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
Viewer_live<Draw_options, Camera, Tree_view, Aux>
viewer_live(Draw_options& draw_opts, Camera& camera, glm::vec4& clear_color, Tree_view& tree_view, Aux& aux_view,
            bool& colors_open, bool& ssao, float& ssao_radius_m, float& ssao_bias_m, float& ssao_strength, Viewer_colors colors)
{
  return Viewer_live<Draw_options, Camera, Tree_view, Aux>{draw_opts,   camera,        clear_color, tree_view,
                                                           aux_view,    colors_open,   ssao,        ssao_radius_m,
                                                           ssao_bias_m, ssao_strength, colors};
}

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
void apply_viewer_prefs(const Viewer_prefs& prefs, Viewer_live<Draw_options, Camera, Tree_view, Aux>& live)
{
  live.draw_opts.back_face_cull       = prefs.back_face_cull;
  live.draw_opts.edges                = prefs.edges;
  live.draw_opts.lighting             = prefs.lighting;
  live.draw_opts.depth_test           = prefs.depth_test;
  live.draw_opts.grid                 = prefs.grid;
  live.draw_opts.light_radius_m       = prefs.light_radius_m;
  live.draw_opts.light_intensity      = prefs.light_intensity;
  live.draw_opts.ambient              = prefs.ambient;
  live.draw_opts.grid_spacing_m       = prefs.grid_spacing_m;
  live.camera.move_speed_mps          = prefs.move_speed_mps;
  live.clear_color.x                  = prefs.clear_r;
  live.clear_color.y                  = prefs.clear_g;
  live.clear_color.z                  = prefs.clear_b;
  live.tree_view.open                 = prefs.tree_open;
  live.tree_view.annotate_solid_faces = prefs.annotate_solid_faces;
  live.tree_view.annotate_solid_cell  = prefs.annotate_solid_cell;
  live.colors_open                    = prefs.colors_open;
  live.ssao                           = prefs.ssao;
  live.ssao_radius_m                  = prefs.ssao_radius_m;
  live.ssao_bias_m                    = prefs.ssao_bias_m;
  live.ssao_strength                  = prefs.ssao_strength;
  apply_aux_prefs_(prefs, live.aux_view);
  apply_color_(live.colors.plane, prefs.color_plane);
  apply_color_(live.colors.face, prefs.color_face);
  apply_color_(live.colors.outline, prefs.color_outline);
  apply_color_(live.colors.solid_cell, prefs.color_solid_cell);
  apply_color_(live.colors.player_aabb, prefs.color_player_aabb);
  apply_color_(live.colors.frustum, prefs.color_frustum);
  apply_color_(live.colors.camera_line, prefs.color_camera_line);
  apply_color_(live.colors.active_portal, prefs.color_active_portal);
  apply_color_(live.colors.portal, prefs.color_portal);
  apply_color_(live.colors.portal_tree, prefs.color_portal_tree);
  apply_color_(live.colors.portal_look, prefs.color_portal_look);
  apply_color_(live.colors.portal_initial, prefs.color_portal_initial);
  apply_color_(live.colors.portal_hover, prefs.color_portal_hover);
  apply_color_(live.colors.portal_outline, prefs.color_portal_outline);
  apply_color_(live.colors.active_edge, prefs.color_active_edge);
  apply_color_(live.colors.active_miss, prefs.color_active_miss);
  apply_color_(live.colors.active_miss_edge, prefs.color_active_miss_edge);
  if (live.colors.portal_outline_thickness)
    *live.colors.portal_outline_thickness = prefs.portal_outline_thickness;

  if (live.colors.portal_outline_unit)
    *live.colors.portal_outline_unit = prefs.portal_outline_unit;

  if (live.colors.bloom_enabled)
    *live.colors.bloom_enabled = prefs.bloom_enabled;

  if (live.colors.bloom_intensity)
    *live.colors.bloom_intensity = prefs.bloom_intensity;

  if (live.colors.bloom_radius_px)
    *live.colors.bloom_radius_px = prefs.bloom_radius_px;
}

template <typename Draw_options, typename Camera, typename Tree_view, typename Aux>
void capture_viewer_prefs(Viewer_prefs& prefs, const Viewer_live<Draw_options, Camera, Tree_view, Aux>& live)
{
  prefs.back_face_cull       = live.draw_opts.back_face_cull;
  prefs.edges                = live.draw_opts.edges;
  prefs.lighting             = live.draw_opts.lighting;
  prefs.depth_test           = live.draw_opts.depth_test;
  prefs.grid                 = live.draw_opts.grid;
  prefs.light_radius_m       = live.draw_opts.light_radius_m;
  prefs.light_intensity      = live.draw_opts.light_intensity;
  prefs.ambient              = live.draw_opts.ambient;
  prefs.grid_spacing_m       = live.draw_opts.grid_spacing_m;
  prefs.move_speed_mps       = live.camera.move_speed_mps;
  prefs.clear_r              = live.clear_color.x;
  prefs.clear_g              = live.clear_color.y;
  prefs.clear_b              = live.clear_color.z;
  prefs.tree_open            = live.tree_view.open;
  prefs.annotate_solid_faces = live.tree_view.annotate_solid_faces;
  prefs.annotate_solid_cell  = live.tree_view.annotate_solid_cell;
  prefs.colors_open          = live.colors_open;
  prefs.ssao                 = live.ssao;
  prefs.ssao_radius_m        = live.ssao_radius_m;
  prefs.ssao_bias_m          = live.ssao_bias_m;
  prefs.ssao_strength        = live.ssao_strength;
  capture_aux_prefs_(prefs, live.aux_view);
  capture_color_(prefs.color_plane, live.colors.plane);
  capture_color_(prefs.color_face, live.colors.face);
  capture_color_(prefs.color_outline, live.colors.outline);
  capture_color_(prefs.color_solid_cell, live.colors.solid_cell);
  capture_color_(prefs.color_player_aabb, live.colors.player_aabb);
  capture_color_(prefs.color_frustum, live.colors.frustum);
  capture_color_(prefs.color_camera_line, live.colors.camera_line);
  capture_color_(prefs.color_active_portal, live.colors.active_portal);
  capture_color_(prefs.color_portal, live.colors.portal);
  capture_color_(prefs.color_portal_tree, live.colors.portal_tree);
  capture_color_(prefs.color_portal_look, live.colors.portal_look);
  capture_color_(prefs.color_portal_initial, live.colors.portal_initial);
  capture_color_(prefs.color_portal_hover, live.colors.portal_hover);
  capture_color_(prefs.color_portal_outline, live.colors.portal_outline);
  capture_color_(prefs.color_active_edge, live.colors.active_edge);
  capture_color_(prefs.color_active_miss, live.colors.active_miss);
  capture_color_(prefs.color_active_miss_edge, live.colors.active_miss_edge);
  if (live.colors.portal_outline_thickness)
    prefs.portal_outline_thickness = *live.colors.portal_outline_thickness;

  if (live.colors.portal_outline_unit)
    prefs.portal_outline_unit = *live.colors.portal_outline_unit;

  if (live.colors.bloom_enabled)
    prefs.bloom_enabled = *live.colors.bloom_enabled;

  if (live.colors.bloom_intensity)
    prefs.bloom_intensity = *live.colors.bloom_intensity;

  if (live.colors.bloom_radius_px)
    prefs.bloom_radius_px = *live.colors.bloom_radius_px;
}

} // namespace view

} // namespace qt
