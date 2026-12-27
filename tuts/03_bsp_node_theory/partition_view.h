#pragma once

#include "geom/aabb.h"
#include "geom/plane.h"

#include <geom/mesh.h> // lesson 02
#include <geom/polygon.h>

#include <glm/glm.hpp>

#include <vector>

struct Split_settings
{
  bool  enabled           = true;
  bool  use_polygon_plane = false;
  int   polygon_index     = 0;
  int   plane             = 0; // 0 X, 1 Y, 2 Z, c_split_plane_tilt_35
  float offset            = 3.0f;
  bool  flip              = false;
};

constexpr int c_split_plane_tilt_35 = 3;

Plane split_plane(const Split_settings& settings, const qt::Convex_polys& world);

qt::Convex_polys build_shown_polygons(const Split_settings& settings,
                                                 const qt::Convex_polys& world,
                                                 Polygon_partition& partition_out);

// Axis-aligned box around every polygon vertex. `polygons` must not be empty.
Aabb polygon_bounds(const qt::Convex_polys& polygons);

// The split plane as an unfilled wireframe patch, clipped to a box 1.5 times the world AABB. Empty
// when the plane misses that box. Edges only.
qt::Mesh split_plane_overlay_mesh(const Plane& plane, const qt::Convex_polys& world, const glm::vec3& color);
