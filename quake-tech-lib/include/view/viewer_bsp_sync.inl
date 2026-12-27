// Template implementations for viewer_bsp_sync.h (included only from that header).

#include <algorithm>

namespace qt
{

namespace view
{

template <typename Tree, typename Layout, typename Renderer, typename Pick, typename Tree_view, typename PathStep>
void sync_bsp_node_overlays(Renderer& renderer, Viewer_bsp_overlay_cache& cache, const Tree& node_tree,
                            const Tree& diagram_tree, const Layout& diagram_layout, const Aabb& world_box,
                            const glm::vec3& camera_position, int32_t highlight, const Pick& pick,
                            const Tree_view& tree_view, bool show_node_plane, bool tree_faces,
                            const glm::vec3& plane_color, const glm::vec3& face_color,
                            const glm::vec3& outline_color, const glm::vec3& solid_cell_color, float face_lift_m)
{
  const bool over_solid_term = tree_view.hovered_terminator >= 0 &&
                               diagram_layout.terminators[static_cast<size_t>(tree_view.hovered_terminator)].solid;
  const bool annotate_cell   = over_solid_term && tree_view.annotate_solid_cell;

  const int32_t plane_node = show_node_plane && tree_faces ? highlight : -1;
  if (show_node_plane && plane_node != cache.shown_plane)
  {
    cache.shown_plane = plane_node;
    if (plane_node >= 0)
      renderer.set_overlay(
          Overlay_slot::Plane,
          plane_overlay_mesh(
              node_tree.planes[static_cast<size_t>(node_tree.nodes[static_cast<size_t>(plane_node)].plane)], world_box,
              plane_color, face_lift_m),
          false);
    else
      renderer.set_overlay(Overlay_slot::Plane, Mesh{});
  }

  const int32_t cell_term = annotate_cell ? tree_view.hovered_terminator : -1;
  const int32_t face_id =
      tree_faces ? (-2 - highlight) : (annotate_cell ? (-1000 - cell_term) : pick.polygon);
  const int32_t face_steps =
      (tree_faces || annotate_cell)
          ? 5
          : (pick.polygon >= 0 ? static_cast<int32_t>(outline_width_m(pick.distance_m) * 500.0f) : 0);
  if (face_id != cache.shown_face || face_steps != cache.shown_face_steps || cell_term != cache.shown_solid_cell_term ||
      camera_position != cache.shown_player_aabb)
  {
    cache.shown_face            = face_id;
    cache.shown_face_steps      = face_steps;
    cache.shown_solid_cell_term = cell_term;
    cache.shown_player_aabb     = camera_position;
    Mesh faces;
    Mesh outlines;
    if (tree_faces)
    {
      const auto& node  = node_tree.nodes[static_cast<size_t>(highlight)];
      const float width = static_cast<float>(face_steps) / 500.0f;
      Convex_polys node_faces;
      node_faces.reserve(node.polygon_count);
      for (uint32_t k = 0; k < node.polygon_count; ++k)
      {
        const Convex_poly& face = node_tree.polygons[static_cast<size_t>(node.first_polygon) + k];
        node_faces.push_back(face);
        append_mesh(faces, face_overlay_mesh(face, face_lift_m, face_color));
      }
      if (node.polygon_count <= 1)
      {
        if (node.polygon_count == 1)
          append_mesh(outlines, face_outline_mesh(node_faces[0], width, face_lift_m, outline_color));
      }
      else
        append_mesh(outlines, region_outline_mesh(node_faces, width, face_lift_m, outline_color));
    }

    if (annotate_cell)
    {
      const auto& term = diagram_layout.terminators[static_cast<size_t>(cell_term)];
      std::vector<PathStep> path;
      if (bsp_path_to_terminator(diagram_tree, term.parent, term.is_back, path))
        append_mesh(faces,
                    solid_cell_overlay_mesh(diagram_tree, path, world_box, solid_cell_color, face_lift_m));
    }
    else if (pick.polygon >= 0 && !tree_faces)
    {
      const Convex_poly& face = node_tree.polygons[static_cast<size_t>(pick.polygon)];
      append_mesh(faces, face_overlay_mesh(face, face_lift_m, face_color));
      append_mesh(outlines,
                  face_outline_mesh(face, static_cast<float>(face_steps) / 500.0f, face_lift_m, outline_color));
    }
    cache.overlay_face_scene = faces;
    renderer.set_overlay(Overlay_slot::Face, cache.overlay_face_scene, false);
    renderer.set_overlay(Overlay_slot::Outline, outlines, false);
  }
}

template <typename Tree, typename Renderer>
void sync_bsp_node_mesh(Viewer_bsp_mesh_cache& cache, Renderer& renderer, Mesh& mesh, bool use_bsp_order,
                        bool tree_faces, int32_t highlight, const Tree& tree, const glm::vec3& eye,
                        const Convex_polys& world, bool* shown_leaf)
{
  std::vector<uint32_t> want_order;
  if (use_bsp_order)
    bsp_back_to_front(tree, eye, want_order);
  const int32_t want_highlight = (use_bsp_order && tree_faces) ? highlight : -1;
  const bool     leaf_switch   = shown_leaf && *shown_leaf;
  if (cache.mesh_dirty || leaf_switch || want_order != cache.shown_order || want_highlight != cache.shown_highlight)
  {
    if (want_highlight >= 0)
      fill_bsp_node_highlight(tree, want_highlight, cache.highlight_state);
    else
      cache.highlight_state.clear();

    if (want_order.empty())
      mesh = build_mesh(world);
    else
      mesh = build_mesh(tree.polygons, want_order, cache.highlight_state);
    renderer.set_mesh(mesh);
    cache.shown_order     = std::move(want_order);
    cache.shown_highlight = want_highlight;
    cache.mesh_dirty      = false;
    if (shown_leaf)
      *shown_leaf = false;
  }
}

} // namespace view

} // namespace qt