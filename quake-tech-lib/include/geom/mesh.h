#pragma once

// The triangle / edge index lists the renderer draws.

#include <geom/polygon.h> // lesson 02

#include <cstddef>
#include <cstdint>
#include <vector>

// Interleaved vertex as uploaded to the GPU. 36 bytes: attribute 0 at offset 0,
// attribute 1 at offset 12, attribute 2 at offset 24.

namespace qt
{

struct Vertex
{
  glm::vec3 position{0.0f};
  glm::vec3 color{1.0f};
  glm::vec3 normal{0.0f, 0.0f, 1.0f};
};
static_assert(sizeof(Vertex) == 36, "Vertex layout must match the WebGPU attribute offsets");

// A contiguous run of triangle indices in Mesh::triangle_indices (one leaf's polygons, say).
struct Index_range
{
  uint32_t first{0};
  uint32_t count{0};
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

// Same mesh, emitting `polygons[order[i]]` in that sequence. An empty order draws `polygons` in list order.
// An index outside `polygons` is skipped.
Mesh build_mesh(const std::vector<Convex_polygon>& polygons, const std::vector<uint32_t>& order);

// Per-polygon highlight for the ordered build. Index matches `polygons[i]`, not the draw slot.
constexpr uint8_t c_mesh_highlight_none    = 0;
constexpr uint8_t c_mesh_highlight_node    = 1;
constexpr uint8_t c_mesh_highlight_subtree = 2;

// Ordered mesh whose face colors come from `highlight[polygon_index]`. An empty highlight keeps each polygon color.
// Node faces mix toward yellow; subtree faces mix toward cyan. A missing highlight entry keeps the polygon color.
Mesh build_mesh(const std::vector<Convex_polygon>& polygons, const std::vector<uint32_t>& order,
                const std::vector<uint8_t>& highlight);

} // namespace qt
