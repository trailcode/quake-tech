#pragma once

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

Plane split_plane(const Split_settings& settings, const std::vector<qt::Convex_polygon>& world);

std::vector<qt::Convex_polygon> build_shown_polygons(const Split_settings& settings,
                                                 const std::vector<qt::Convex_polygon>& world,
                                                 Polygon_partition& partition_out);

// Axis-aligned box around every polygon vertex. `polygons` must not be empty.
void polygon_bounds(const std::vector<qt::Convex_polygon>& polygons, glm::vec3& box_min, glm::vec3& box_max);

// The split plane as an unfilled wireframe patch, clipped to a box 1.5 times the world AABB. Empty
// when the plane misses that box. Edges only.
qt::Mesh split_plane_overlay_mesh(const Plane& plane, const std::vector<qt::Convex_polygon>& world, const glm::vec3& color);
