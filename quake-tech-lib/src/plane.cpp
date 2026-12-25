#include <geom/plane.h> // lesson 03

#include <cassert>
#include <cmath>
#include <utility>

namespace qt
{

namespace
{
Side side_of_(float signed_distance, float epsilon);
} // namespace

Plane plane_from_polygon(const Convex_polygon& polygon)
{
  const glm::vec3 n = polygon.normal();

  // Average over the vertices so rounding error in any single vertex matters less.
  glm::vec3 centroid(0.0f);
  for (const glm::vec3& v : polygon.vertices)
    centroid += v;
  centroid /= static_cast<float>(polygon.vertices.size());

  Plane plane;
  plane.normal   = n;
  plane.distance = glm::dot(n, centroid);
  return plane;
}

Plane plane_from_point_normal(const glm::vec3& point, const glm::vec3& normal)
{
  Plane plane;
  plane.normal   = glm::normalize(normal);
  plane.distance = glm::dot(plane.normal, point);
  return plane;
}

bool polygon_contains_point(const Convex_polygon& polygon, const glm::vec3& point, float epsilon)
{
  const glm::vec3 n     = polygon.normal();
  const size_t    count = polygon.vertices.size();
  for (size_t i = 0; i < count; ++i)
  {
    const glm::vec3& a    = polygon.vertices[i];
    const glm::vec3& b    = polygon.vertices[(i + 1) % count];
    const glm::vec3  edge = b - a;
    const float      len  = glm::length(edge);
    if (len < 1e-6f)
      continue; // duplicate vertex: no edge to test

    // For counterclockwise winding seen from the normal, the polygon interior is to the left of each edge.
    const glm::vec3 inward = glm::cross(n, edge) / len;
    if (glm::dot(inward, point - a) < -epsilon)
      return false;
  }
  return true;
}

Plane flip_plane(const Plane& plane)
{
  Plane flipped;
  flipped.normal   = -plane.normal;
  flipped.distance = -plane.distance;
  return flipped;
}

Side classify_point(const Plane& plane, const glm::vec3& point, float epsilon)
{
  return side_of_(plane.signed_distance(point), epsilon);
}

Polygon_class classify_polygon(const Plane& plane, const Convex_polygon& polygon, float epsilon)
{
  size_t front = 0;
  size_t back  = 0;
  for (const glm::vec3& v : polygon.vertices)
    if (const Side side = classify_point(plane, v, epsilon); side == Side::Front)
      ++front;
    else if (side == Side::Back)
      ++back;

  // Vertices that are on the plane count for neither side.
  if (front == 0 && back == 0)
    return Polygon_class::On;

  if (back == 0)
    return Polygon_class::Front;

  if (front == 0)
    return Polygon_class::Back;

  return Polygon_class::Spanning;
}

Polygon_split split_polygon(const Plane& plane, const Convex_polygon& polygon, float epsilon)
{
  assert(classify_polygon(plane, polygon, epsilon) == Polygon_class::Spanning && "split_polygon needs a spanning polygon");

  Polygon_split result;
  result.front.color = polygon.color;
  result.back.color  = polygon.color;
  // Both pieces lie in the same polygon's region, so both inherit "used" (lesson 06).
  result.front.used_as_splitter = polygon.used_as_splitter;
  result.back.used_as_splitter  = polygon.used_as_splitter;

  const size_t count = polygon.vertices.size();
  for (size_t i = 0; i < count; ++i)
  {
    const glm::vec3& a = polygon.vertices[i];
    const glm::vec3& b = polygon.vertices[(i + 1) % count];

    const float da = plane.signed_distance(a);
    const float db = plane.signed_distance(b);
    const Side  sa = side_of_(da, epsilon);
    const Side  sb = side_of_(db, epsilon);

    // Keep the vertex itself: an on-plane vertex belongs to both pieces.
    if (sa == Side::On)
    {
      result.front.vertices.push_back(a);
      result.back.vertices.push_back(a);
    }
    else if (sa == Side::Front)
      result.front.vertices.push_back(a);
    else
      result.back.vertices.push_back(a);

    // The edge a -> b crosses the plane strictly (neither end on it): add the crossing to both pieces.
    const bool crosses = (sa == Side::Front && sb == Side::Back) || (sa == Side::Back && sb == Side::Front);
    if (crosses)
    {
      const float     t = da / (da - db);
      const glm::vec3 p = a + (b - a) * t;
      result.front.vertices.push_back(p);
      result.back.vertices.push_back(p);
    }
  }

  return result;
}

Polygon_partition partition_polygons(const Plane& plane, const std::vector<Convex_polygon>& polygons, float epsilon)
{
  Polygon_partition out;
  for (const Convex_polygon& polygon : polygons)
  {
    switch (classify_polygon(plane, polygon, epsilon))
    {
      case Polygon_class::Front:
        out.front.push_back(polygon);
        break;

      case Polygon_class::Back:
        out.back.push_back(polygon);
        break;

      case Polygon_class::On:
        out.on.push_back(polygon);
        break;

      case Polygon_class::Spanning:
      {
        Polygon_split split = split_polygon(plane, polygon, epsilon);
        out.front.push_back(std::move(split.front));
        out.back.push_back(std::move(split.back));
        ++out.split_count;
        break;
      }
    }
  }
  return out;
}

namespace
{
Side side_of_(float signed_distance, float epsilon)
{
  if (std::abs(signed_distance) <= epsilon)
    return Side::On;

  return signed_distance > 0.0f ? Side::Front : Side::Back;
}
} // namespace

} // namespace qt
