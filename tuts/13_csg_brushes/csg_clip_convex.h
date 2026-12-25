#pragma once

// Convex-brush CSG for lesson 12: clip face polygons against another brush's outward planes.
// Normals point into empty. Not the lesson-13 tree clipper; same boolean rules and coplanar policy.

#include <csg/bool.h> // lesson 12
#include "csg_fixture.h"
#include <geom/polygon.h> // lesson 02

#include <vector>

// Boolean of two closed convex solids given as face lists. Result fragments use source A/B and
// flipped for difference cavity walls.
std::vector<Csg_fragment> csg_clip_convex(qt::Csg_op op, const std::vector<qt::Convex_polygon>& faces_a,
                                          const std::vector<qt::Convex_polygon>& faces_b);
