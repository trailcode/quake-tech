#pragma once

// Optional 2D prototype (lesson 12): clip a segment against a convex brush made of inward
// half-planes. Inside is the front of every plane. Not the 3D tree clipper.

#include <geom/plane.h> // lesson 03

#include <glm/glm.hpp>

#include <vector>

namespace qt
{

struct Csg_seg2
{
  glm::vec2 a{0.0f};
  glm::vec2 b{0.0f};
};

// Axis-aligned square as four inward planes (XY; plane.normal.z is 0).
std::vector<Plane> csg_square2d_planes(const glm::vec2& min, const glm::vec2& max);

bool csg_point_in_brush2d(const std::vector<Plane>& inward, const glm::vec2& p);

// Parts of `seg` that lie inside every inward plane.
std::vector<Csg_seg2> csg_clip_segment_inside(const std::vector<Plane>& inward, const Csg_seg2& seg);

// Parts of `seg` that lie outside the brush (the complement pieces on the line).
std::vector<Csg_seg2> csg_clip_segment_outside(const std::vector<Plane>& inward, const Csg_seg2& seg);

float csg_seg2_length(const Csg_seg2& seg);

} // namespace qt
