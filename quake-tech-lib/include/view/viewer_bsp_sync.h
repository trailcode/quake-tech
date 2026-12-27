#pragma once

// BSP viewer frame caches and sync (lesson 04+). Include the lesson overlay API before this header
// (`render_overlay.h` in lesson 04, `<render/overlay.h>` elsewhere).

#include <bsp/query.h>
#include <geom/mesh.h>
#include <view/viewer_glue.h>

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace qt
{

namespace view
{

// Re-upload node mesh when BSP order or node highlight changes.
struct Viewer_bsp_mesh_cache
{
  bool                  mesh_dirty{true};
  std::vector<uint32_t> shown_order;
  std::vector<uint8_t>  highlight_state;
  int32_t               shown_highlight{-1};
  bool                  shown_leaf{false}; // leaf mesh on GPU (lesson 06+)

  void invalidate_mesh()
  {
    mesh_dirty      = true;
    shown_order.clear();
    shown_highlight = -1;
  }
};

// Rebuild highlight overlays only when pick / tree / annotate inputs change.
struct Viewer_bsp_overlay_cache
{
  int32_t   shown_plane{-1};
  int32_t   shown_face{-1};
  int32_t   shown_face_steps{0};
  int32_t   shown_solid_cell_term{-1};
  glm::vec3 shown_player_aabb{1.0e9f};
  Mesh      overlay_face_scene;

  void invalidate_picks()
  {
    shown_plane       = -1;
    shown_face        = -2;
    shown_player_aabb = glm::vec3(1.0e9f);
  }
};

// Portal accent wires (lesson 07+).
struct Viewer_portal_overlay_cache
{
  int32_t shown_portal_tree{-1};
  int32_t shown_portal_look{-1};
  int32_t shown_portal_hover{-1};

  bool keys_changed(int32_t tree_portal, int32_t look_portal, int32_t hover_face_node) const
  {
    return tree_portal != shown_portal_tree || look_portal != shown_portal_look ||
           hover_face_node != shown_portal_hover;
  }

  void mark_shown(int32_t tree_portal, int32_t look_portal, int32_t hover_face_node)
  {
    shown_portal_tree  = tree_portal;
    shown_portal_look  = look_portal;
    shown_portal_hover = hover_face_node;
  }
};

template <typename Tree, typename Layout, typename Renderer, typename Pick, typename Tree_view,
          typename PathStep = qt::Bsp_path_step>
void sync_bsp_node_overlays(Renderer& renderer, Viewer_bsp_overlay_cache& cache, const Tree& node_tree,
                            const Tree& diagram_tree, const Layout& diagram_layout, const Aabb& world_box,
                            const glm::vec3& camera_position, int32_t highlight, const Pick& pick,
                            const Tree_view& tree_view, bool show_node_plane, bool tree_faces,
                            const glm::vec3& plane_color, const glm::vec3& face_color,
                            const glm::vec3& outline_color, const glm::vec3& solid_cell_color, float face_lift_m);

template <typename Tree, typename Renderer>
void sync_bsp_node_mesh(Viewer_bsp_mesh_cache& cache, Renderer& renderer, Mesh& mesh, bool use_bsp_order,
                        bool tree_faces, int32_t highlight, const Tree& tree, const glm::vec3& eye,
                        const Convex_polys& world, bool* shown_leaf = nullptr);

} // namespace view

} // namespace qt

#include "viewer_bsp_sync.inl"