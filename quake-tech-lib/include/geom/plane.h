#pragma once

// Planes, point and polygon classification, and polygon splitting: the primitives a BSP compiler asks for
// millions of times ("which side of this plane is that?").
//
// Epsilon policy (decided in lesson 03):
//   - Float math, one tolerance for everything: c_plane_epsilon = 1e-4 m (0.1 mm).
//   - A vertex within epsilon of a plane is ON the plane. classify_point, classify_polygon, and
//     split_polygon all use the same epsilon, so they can never disagree about a vertex.
//   - Revisit (double precision for the compiler) if lesson 04 or later produces sliver polygons.
//
// Plane equation: dot(normal, p) == distance. Positive signed distance is the front side.
// On-plane polygons: partition_polygons reports them separately. The lesson 04 compiler keeps the ones that
// face the same way as the splitter in the node and sends the opposite-facing ones to the back list.

#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstddef>
#include <vector>

namespace qt
{

constexpr float c_plane_epsilon = 1e-4f;

struct Plane
{
  glm::vec3 normal{0.0f, 0.0f, 1.0f}; // unit length
  float     distance{0.0f};           // dot(normal, p) for points p on the plane

  float signed_distance(const glm::vec3& p) const { return glm::dot(normal, p) - distance; }
};

enum class Side
{
  Front,
  Back,
  On
};

enum class Polygon_class
{
  Front,    // every vertex front or on, at least one front
  Back,     // every vertex back or on, at least one back
  On,       // every vertex on the plane (coplanar)
  Spanning  // at least one vertex strictly front and one strictly back
};

// Plane containing the polygon, normal pointing to the polygon's front side.
Plane plane_from_polygon(const Convex_polygon& polygon);

// Plane through `point` with the given normal (normalized here; must be non-zero).
Plane plane_from_point_normal(const glm::vec3& point, const glm::vec3& normal);

// True if `point` (assumed to lie on the polygon's plane) is inside the polygon or within `epsilon` of its edge.
// Later tutorials use this for segment queries: a segment that crosses a node plane inside a node polygon hits a wall.
bool polygon_contains_point(const Convex_polygon& polygon, const glm::vec3& point, float epsilon = c_plane_epsilon);

// Same plane, front and back swapped.
Plane flip_plane(const Plane& plane);

Side          classify_point(const Plane& plane, const glm::vec3& point, float epsilon = c_plane_epsilon);
Polygon_class classify_polygon(const Plane& plane, const Convex_polygon& polygon, float epsilon = c_plane_epsilon);

// The two pieces of a spanning polygon. Both keep the original winding and color. The new vertices lie on
// the plane and are shared by the two pieces (the same positions appear in both).
struct Polygon_split
{
  Convex_polygon front;
  Convex_polygon back;
};

// Precondition: classify_polygon(plane, polygon, epsilon) == Polygon_class::Spanning (asserted).
Polygon_split split_polygon(const Plane& plane, const Convex_polygon& polygon, float epsilon = c_plane_epsilon);

// Sort polygons against a plane, splitting the spanning ones. This is one step of the BSP recursion.
struct Polygon_partition
{
  std::vector<Convex_polygon> front;
  std::vector<Convex_polygon> back;
  std::vector<Convex_polygon> on;
  size_t                      split_count{0}; // how many input polygons were split
};

Polygon_partition partition_polygons(const Plane& plane, const std::vector<Convex_polygon>& polygons,
                                     float epsilon = c_plane_epsilon);

} // namespace qt
