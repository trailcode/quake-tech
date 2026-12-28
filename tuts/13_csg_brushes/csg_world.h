#pragma once

// Scripted rooms-and-corridors world from brush CSG (lesson 13). Pure CPU.
// Outer solid hull minus the union of room and corridor cavities; doorways are extra differences
// so wall volume stays solid and portals shrink to the opening.

#include "csg_brush.h"
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

struct Csg_world_timings
{
  float       brush_ms{0.0f};
  float       clip_ms{0.0f};
  float       leaf_ms{0.0f};
  float       portal_ms{0.0f};
  float       pvs_ms{0.0f};
  float       validate_ms{0.0f};
  size_t      fragment_count{0};
  size_t      leaf_count{0};
  size_t      portal_count{0};
  size_t      pvs_visible_pairs{0};
  bool        sealed{false};
  std::string validate_message;
};

// Two rooms joined by a corridor cavity, carved from a sealed solid hull. Doorway is an explicit
// difference through the shared wall remnant so the opening is a true carved tunnel.
qt::Convex_polys csg_scripted_rooms_world();

// Same geometry, plus compile / portal / PVS timings and validator result for the ImGui panel and tests.
qt::Convex_polys csg_scripted_rooms_world(Csg_world_timings& timings);
