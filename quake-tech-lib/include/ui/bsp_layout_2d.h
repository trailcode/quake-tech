#pragma once

// Tidy 2D diagram layout for a solid node tree (<bsp/compile_node.h>). Pure math, no ImGui, so it is unit tested.
//
// Coordinates are abstract grid units: x is a "slot" across the page, y is a row down the page (root row 0).
//   - Every terminator (the solid / empty leaves) gets its own slot, numbered left to right in the order a
//     front-first walk reaches them, so the front subtree is always drawn on the left of the back subtree.
//   - A node sits over the midpoint of its two children, which keeps edges short and never crossing.
// The UI multiplies by a pixel spacing; nothing here knows about pixels.

#include <bsp/compile_node.h> // lesson 04

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace qt
{

struct Bsp_layout_terminator
{
  glm::vec2 pos{0.0f};      // slot, row
  int32_t   parent{-1};     // node index, or -1 when the whole tree is a single terminator (no geometry)
  bool      is_back{false}; // reached through the parent's back link (false: the front link)
  bool      solid{false};
};

struct Bsp_layout
{
  std::vector<glm::vec2>             node_pos;          // per node: (slot, row); same indexing as Bsp_tree::nodes
  std::vector<Bsp_layout_terminator> terminators;       // left to right
  float                              width_slots{0.0f}; // slots used: the number of terminators
  uint32_t                           rows{0};           // rows used, terminators included
};

Bsp_layout compute_bsp_layout(const Bsp_tree& tree);

} // namespace qt
