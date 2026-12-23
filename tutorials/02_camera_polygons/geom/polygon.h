#pragma once

// Convex polygons: ordered vertices bounding a face, plus a flat color.
//
// Coordinate convention (decided in lesson 02; later lessons assume it):
//
//   | Property   | Choice                                                       |
//   | ---------- | ------------------------------------------------------------ |
//   | Up         | +Z                                                           |
//   | Handedness | Right-handed (glm::lookAtRH, glm::perspectiveRH_ZO)          |
//   | Units      | Meters                                                       |
//   | Yaw        | Rotation about +Z; yaw 0 looks along +X                      |
//   | Pitch      | Rotation about the camera right axis; clamped to +-89 degrees |
//
// Winding: vertices run counterclockwise when seen from the side the normal points to.
// That side is "front". Normals are computed from the first three vertices, so a polygon
// must not start with three collinear vertices.

#include <glm/glm.hpp>

#include <vector>

// Convex polygon: ordered vertices bounding a face, plus a flat color.
struct Convex_polygon
{
  std::vector<glm::vec3> vertices;
  glm::vec3              color{1.0f};

  // Unit normal from the first three vertices: normalize(cross(v1 - v0, v2 - v0)).
  // Asserts that the polygon has at least three vertices and a non-degenerate first corner.
  glm::vec3 normal() const;

  // Area in square meters, as the sum of the fan triangles. Later tutorials use this to check that a split
  // keeps the original area.
  float area() const;
};
