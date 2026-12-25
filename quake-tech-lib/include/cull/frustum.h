#pragma once

// View-frustum planes and AABB tests (lesson 11). Pure CPU: no WebGPU, so the tests run natively.
//
// Planes come from the same view-projection matrix the renderer uses (GLM column-major, WebGPU depth 0..1,
// GLM_FORCE_DEPTH_ZERO_TO_ONE / perspectiveRH_ZO). The near plane is row 2 of that matrix, not the OpenGL
// combination row3+row2 (which assumes clip z in -1..1).
//
// An AABB is kept when it is not fully behind any frustum plane (conservative: a box that straddles a plane
// stays). The test uses the box's positive vertex for the plane normal.

#include <geom/plane.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace qt
{

constexpr size_t c_frustum_plane_count = 6;

enum class Frustum_plane : uint8_t
{
  Left,
  Right,
  Bottom,
  Top,
  Near,
  Far,
};

// Six inward-facing planes, unit normals, in Frustum_plane order. Inside is the front of each plane.
std::array<Plane, c_frustum_plane_count> frustum_planes(const glm::mat4& view_proj);

// True when every corner of [box_min, box_max] is strictly behind `plane` (the positive vertex is behind).
bool aabb_behind_plane(const glm::vec3& box_min, const glm::vec3& box_max, const Plane& plane);

// True when the box is not fully behind any of the six planes. Degenerate (non-positive size) boxes use the
// single point box_min.
bool aabb_in_frustum(const glm::vec3& box_min, const glm::vec3& box_max,
                     const std::array<Plane, c_frustum_plane_count>& planes);

// True when the convex polygon meets the view cone: clip against left/right/bottom/top/far and keep the
// front piece. The near plane is skipped: a portal between the eye and near can still open onto geometry
// past near. Empty or fewer than three vertices: false. A polygon that only touches a plane stays.
bool polygon_in_frustum(const Convex_polygon& polygon, const std::array<Plane, c_frustum_plane_count>& planes);

} // namespace qt
