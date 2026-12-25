#pragma once

#include "geom/plane.h"

#include <geom/polygon.h>

#include <vector>

struct Split_settings
{
  bool  enabled           = true;
  bool  use_polygon_plane = false;
  int   polygon_index     = 0;
  int   axis              = 0;
  float offset            = 3.0f;
  bool  flip              = false;
};

Plane split_plane(const Split_settings& settings, const std::vector<qt::Convex_polygon>& world);

std::vector<qt::Convex_polygon> build_shown_polygons(const Split_settings& settings,
                                                 const std::vector<qt::Convex_polygon>& world,
                                                 Polygon_partition& partition_out);
