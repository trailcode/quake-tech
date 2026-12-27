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
// That side is "front". Normals use Newell's method (lesson 02), so any vertex of the
// polygon may be collinear with its neighbors; split pieces rely on this.

#include <glm/glm.hpp>

#include <vector>

// Convex polygon: ordered vertices bounding a face, plus a flat color.
struct Convex_poly
{
  std::vector<glm::vec3> vertices;
  glm::vec3              color{1.0f};

  // Unit normal by Newell's method (sum over edges), so it does not depend on which three vertices come first.
  // Asserts that the polygon has at least three vertices and a non-zero area.
  glm::vec3 normal() const;

  // Area in square meters (half the length of the Newell sum). Later tutorials use this to check that a split
  // keeps the original area.
  float area() const;
};

using Convex_polys = std::vector<Convex_poly>;
