#pragma once

// Convex polygons and the triangle / edge index lists the renderer draws.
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

#include <cstddef>
#include <cstdint>
#include <vector>

// Interleaved vertex as uploaded to the GPU. 36 bytes: attribute 0 at offset 0,
// attribute 1 at offset 12, attribute 2 at offset 24.
struct Vertex
{
  glm::vec3 position{0.0f};
  glm::vec3 color{1.0f};
  glm::vec3 normal{0.0f, 0.0f, 1.0f};
};
static_assert(sizeof(Vertex) == 36, "Vertex layout must match the WebGPU attribute offsets");

// Convex polygon: ordered vertices bounding a face, plus a flat color.
struct Convex_polygon
{
  std::vector<glm::vec3> vertices;
  glm::vec3              color{1.0f};

  // Unit normal from the first three vertices: normalize(cross(v1 - v0, v2 - v0)).
  // Asserts that the polygon has at least three vertices and a non-degenerate first corner.
  glm::vec3 normal() const;
};

// Flat lists ready for upload. Triangle and edge indices refer to `vertices`.
struct Mesh
{
  std::vector<Vertex>   vertices;
  std::vector<uint32_t> triangle_indices; // 3 per triangle
  std::vector<uint32_t> edge_indices;     // 2 per edge (LineList)
};

// Fan triangulation of a convex polygon with `vertex_count` vertices: (0, i, i+1) for i in 1..n-2.
// Returns 3 * (vertex_count - 2) indices, relative to the polygon's first vertex.
std::vector<uint32_t> triangulate_fan(size_t vertex_count);

// Build one mesh from polygons. Vertices are not shared between polygons (each polygon
// keeps its own normal and color), so the vertex buffer is the concatenation of all polygons.
Mesh build_mesh(const std::vector<Convex_polygon>& polygons);
