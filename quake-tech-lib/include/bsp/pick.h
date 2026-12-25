#pragma once

// Mouse picking against the solid node tree's polygons (lesson 04). Pure CPU: no ImGui, no WebGPU.
//
// The viewer turns the mouse position into a ray, finds the nearest face the ray hits, and names the node that owns
// that face, so the BSP tree window can mark it.

#include <bsp/compile_node.h> // lesson 04
#include <geom/polygon.h>     // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace qt
{

struct Bsp_pick_ray
{
  glm::vec3 origin{0.0f};
  glm::vec3 direction{0.0f, 0.0f, 1.0f}; // unit length
};

// The ray through a screen point. ndc_x and ndc_y are normalized device coordinates, each in [-1, 1], with +y up
// (so the screen center is 0, 0). `view_proj` is the transform the scene is drawn with; depth runs 0 (near) to 1
// (far), as in WebGPU. The origin is on the near plane.
Bsp_pick_ray bsp_screen_ray(const glm::mat4& view_proj, float ndc_x, float ndc_y);

struct Bsp_pick
{
  int32_t polygon{-1};      // index into tree.polygons; -1 when the ray hits nothing
  int32_t node{-1};         // the node that owns that polygon; -1 when nothing was hit
  float   distance_m{0.0f}; // from the ray origin to the hit
};

// The nearest polygon the ray hits from the front, meaning the ray runs against the polygon's normal. A face seen
// from behind is skipped: it is culled when drawn, and solid space is never visible.
Bsp_pick bsp_pick_polygon(const Bsp_tree& tree, const Bsp_pick_ray& ray);

// Nearest front-facing polygon in a list (lessons 02-03, before a compiled tree). `node` is always -1.
Bsp_pick pick_polygon_list(const std::vector<Convex_polygon>& polygons, const Bsp_pick_ray& ray);

} // namespace qt
