#pragma once

// "BSP tree" window: the compiled solid node tree drawn as a diagram (ImGui draw lists, no textures).
// "BSP tree options" holds zoom, compact, rotate, pin, and Solid S annotate.
//
//   - Default view is Rotate CCW with Compact 0.75: the root sits on the left, front children hang down,
//     and back children hang up. Uncheck Rotate CCW for front children on the left and back children on the right
//     (layout in <ui/bsp_layout_2d.h>).
//   - Orange: the path the camera takes through the tree, ending in the terminator the camera is in.
//   - Green node: the node's polygons face the camera and are inside the view frustum (occlusion is ignored).
//   - Hover a node: it becomes the "highlight" node. Click a node to pin it so it stays highlighted after the
//     mouse goes back to the 3D view. The caller turns that into a 3D highlight.
//   - Hover a solid terminator (S): optional 3D annotations (parent faces and/or the solid cell), controlled by
//     annotate_solid_faces / annotate_solid_cell. hovered_terminator is the layout index while the mouse is over
//     an S or E square.
//   - Magenta ring (lesson 04): the node that owns the face the mouse points at in the 3D view (frame.picked_node).
//     It is a separate annotation: it never changes the highlight, the pin, or the hover.
//   - after_legend: optional widgets in BSP tree options (lesson 07 highlight radios). Null: none.
//     hover_help points at the hint line in the tree window. Null: the lesson 04 node-geom line.
//     after_legend may update *hover_help in the same frame as a radio click.

#include <bsp/compile_node.h> // lesson 04
#include <ui/bsp_layout_2d.h> // lesson 04
#include <bsp/query.h>        // lesson 04

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace qt
{

struct Bsp_tree_view_state
{
  bool    open{true};
  bool    options_open{true};
  float   zoom{1.0f};
  float   compact{0.75f};              // 0.75: default edge spacing; lower packs slots and rows
  bool    rotate_ccw{true};            // true: root on the left, growth to the right
  int32_t pinned_node{-1};            // -1: nothing pinned
  bool    annotate_solid_faces{true}; // hover S: light the parent node's faces
  bool    annotate_solid_cell{true};  // hover S: draw the solid half-space cell
  int32_t hovered_terminator{-1};     // layout.terminators index while hovering S/E; -1 none
};

struct Bsp_tree_view_frame
{
  const Bsp_tree*                   tree{nullptr};
  const Bsp_layout*                 layout{nullptr};
  const std::vector<Bsp_path_step>* camera_path{nullptr}; // from bsp_find_path
  int32_t                           camera_terminator{c_child_empty};
  const std::vector<uint8_t>*       in_view{nullptr}; // from bsp_nodes_in_view
  glm::vec3                         eye{0.0f};
  int32_t                           picked_node{-1}; // node that owns the face under the mouse in 3D; -1: none
  void (*after_legend)(void* user){nullptr};
  void*              after_legend_user{nullptr};
  const char* const* hover_help{nullptr};
};

// Draws the tree window and, when options_open, the BSP tree options panel
// (call between ImGui::NewFrame and ImGui::Render). Returns the node to highlight in 3D:
// the node under the mouse, else the parent of a hovered terminator, else the pinned node, else -1.
// Changes `state` (options_open, zoom, compact, rotate_ccw, pin, hovered_terminator, annotate flags).
int32_t draw_bsp_tree_window(Bsp_tree_view_state& state, const Bsp_tree_view_frame& frame);

} // namespace qt
